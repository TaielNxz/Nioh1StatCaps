#include "overlay/ColumnSpacer.h"

#include <cmath>
#include <utility>

namespace nioh::statcaps::overlay {

namespace {

constexpr int SearchAttempts = 5;
constexpr int SearchRetryFrames = 30;
constexpr int MaxFramesNotApplied = 120;
constexpr float Tolerance = 0.5f;

} // namespace

ColumnSpacer::ColumnSpacer(const diagnostic::MemoryReader& memoryReader,
                           const ColumnWriter& columnWriter,
                           std::uintptr_t gameImageBase,
                           Log logWriter)
    : memory(memoryReader), writer(columnWriter), imageBase(gameImageBase), log(std::move(logWriter)) {}

bool ColumnSpacer::update(std::uintptr_t menuLayout, bool isWanted) {
    if ((!isWanted && !hasMoved) || !prepare(menuLayout)) {
        return false;
    }

    std::array<Column, game::MovablePanes.size()> columns;
    for (std::size_t index = 0u; index < columns.size(); ++index) {
        const game::MovablePane& expected = game::MovablePanes[index];
        const std::optional<Column> column = read(index);
        if (!column || (column->x != expected.x && column->x != expected.spreadX)) {
            giveUp("columns: not where expected, left as they are");
            return false;
        }
        columns[index] = *column;
    }

    bool areApplied = true;
    for (std::size_t index = 0u; index < columns.size(); ++index) {
        const Column& column = columns[index];
        const float wanted = isWanted ? game::MovablePanes[index].spreadX : game::MovablePanes[index].x;
        const bool isMoving = column.x != wanted;
        hasMoved = hasMoved || (isMoving && isWanted);
        if (isMoving ? !writer.move(column.positionAddress, column.flagsAddress, wanted)
                     : !column.isApplied && !writer.requestUpdate(column.flagsAddress)) {
            giveUp("columns: ERROR, a position could not be written");
            return false;
        }
        areApplied = areApplied && !isMoving && column.isApplied;
    }

    framesNotApplied = areApplied ? 0 : framesNotApplied + 1;
    if (areApplied) {
        hasMoved = isWanted;
        report(isWanted ? "columns: spread" : "columns: back to the game's positions");
    } else if (framesNotApplied > MaxFramesNotApplied) {
        giveUp("columns: the game did not move them, left as they were");
        return false;
    }
    return isWanted;
}

void ColumnSpacer::reset() noexcept {
    panes.reset();
    panesLayout.reset();
}

bool ColumnSpacer::prepare(std::uintptr_t menuLayout) {
    if (panesLayout != menuLayout) {
        panes.reset();
        panesLayout = menuLayout;
        attemptsLeft = SearchAttempts;
        framesUntilRetry = 0;
        framesNotApplied = 0;
    }
    if (panes) {
        return true;
    }
    if (attemptsLeft == 0 || framesUntilRetry-- > 0) {
        return false;
    }
    --attemptsLeft;
    framesUntilRetry = SearchRetryFrames;
    panes = findPanes(menuLayout);
    if (!panes) {
        report("columns: not recognised, left as they are");
    }
    return panes.has_value();
}

std::optional<ColumnSpacer::Panes> ColumnSpacer::findPanes(std::uintptr_t menuLayout) const {
    const std::optional<std::uintptr_t> nameTable =
        menuLayout == 0u ? std::nullopt : diagnostic::findNameTable(memory, imageBase, menuLayout);
    if (!nameTable) {
        return std::nullopt;
    }
    std::array<std::string, game::MovablePanes.size()> names;
    for (std::size_t index = 0u; index < names.size(); ++index) {
        names[index] = diagnostic::readComponentName(memory, *nameTable, game::MovablePanes[index].component);
        if (names[index].empty()) {
            return std::nullopt;
        }
    }
    Panes found{};
    std::size_t missing = found.size();
    const bool isRead = diagnostic::visitPanes(memory, menuLayout, [&](const diagnostic::PaneReference& pane) {
        const std::string name = diagnostic::readPaneName(memory, pane.name);
        for (std::size_t index = 0u; index < names.size(); ++index) {
            // The game keeps the first one with each name.
            if (found[index].address == 0u && name == names[index]) {
                found[index] = pane;
                --missing;
            }
        }
        return missing > 0u;
    });
    return isRead && missing == 0u ? std::optional<Panes>(found) : std::nullopt;
}

std::optional<ColumnSpacer::Column> ColumnSpacer::read(std::size_t index) const noexcept {
    using diagnostic::readPointer;
    using diagnostic::readValue;
    const diagnostic::PaneReference& pane = (*panes)[index];
    std::uintptr_t vtable = 0u;
    std::uintptr_t name = 0u;
    std::uintptr_t local = 0u;
    std::uintptr_t screen = 0u;
    std::uintptr_t parent = 0u;
    std::uintptr_t parentScreen = 0u;
    float screenX = 0.0f;
    float parentX = 0.0f;
    float parentScale = 0.0f;
    Column column;
    if (!readPointer(memory, pane.address, vtable) || vtable != imageBase + game::MovablePanes[index].vtableRva ||
        !readPointer(memory, pane.address + game::PaneNameOffset, name) || name != pane.name ||
        !readPointer(memory, pane.address + game::PaneLocalMatrixOffset, local) ||
        !readPointer(memory, pane.address + game::PaneScreenMatrixOffset, screen) ||
        !readPointer(memory, pane.address + game::PaneParentOffset, parent) ||
        !readPointer(memory, parent + game::PaneScreenMatrixOffset, parentScreen) ||
        !readValue(memory, parent + game::PaneScreenScaleOffset, parentScale) ||
        !readValue(memory, parentScreen + game::MatrixTranslationOffset, parentX) ||
        !readValue(memory, screen + game::MatrixTranslationOffset, screenX) ||
        !readValue(memory, local + game::MatrixTranslationOffset, column.x)) {
        return std::nullopt;
    }
    column.positionAddress = local + game::MatrixTranslationOffset;
    column.flagsAddress = pane.address + game::PaneFlagsOffset;
    column.isApplied = std::abs(parentX + column.x * parentScale - screenX) < Tolerance;
    return column;
}

// Puts back the columns that are still recognisable and leaves this menu alone.
void ColumnSpacer::giveUp(const std::string& reason) {
    for (std::size_t index = 0u; hasMoved && index < game::MovablePanes.size(); ++index) {
        const std::optional<Column> column = read(index);
        if (column && column->x == game::MovablePanes[index].spreadX) {
            writer.move(column->positionAddress, column->flagsAddress, game::MovablePanes[index].x);
        }
    }
    hasMoved = false;
    panes.reset();
    attemptsLeft = 0;
    report(reason);
}

void ColumnSpacer::report(const std::string& message) {
    if (!reported[message]) {
        reported[message] = true;
        log(message);
    }
}

} // namespace nioh::statcaps::overlay
