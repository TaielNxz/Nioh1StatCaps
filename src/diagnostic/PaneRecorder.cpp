#include "diagnostic/PaneRecorder.h"

#include "diagnostic/LevelUpCapture.h"
#include "diagnostic/MenuPanes.h"
#include "game/PanelLayout.h"

#include <algorithm>
#include <cstdio>
#include <tuple>

namespace nioh::statcaps::diagnostic {

namespace {

constexpr std::uint32_t MaxComponents = 4096u;

std::string csvSafe(std::string text) {
    std::replace_if(
        text.begin(), text.end(), [](char letter) { return letter < ' ' || letter > '~' || letter == ',' || letter == '"'; },
        '_');
    return text;
}

} // namespace

bool PaneRecorder::State::operator==(const State& other) const noexcept {
    // The other flags are internal marks that the game raises and clears.
    const auto values = [](const State& state) {
        return std::make_tuple(state.vtable, state.parent, state.flags & game::PaneHiddenFlag, state.anchor, state.size,
                               state.scale, state.screenScale, state.local, state.screen);
    };
    return values(*this) == values(other);
}

PaneRecorder::PaneRecorder(const MemoryReader& memoryReader, std::uintptr_t gameImageBase)
    : memory(memoryReader), imageBase(gameImageBase) {}

std::string PaneRecorder::csvHeader() {
    return "opening,time_ms,menu_state,component,name,parent,type_rva,visible,flags,anchor,width,height,"
           "scale_x,scale_y,screen_scale_x,screen_scale_y,local_x,local_y,local_z,screen_x,screen_y,screen_z\n";
}

std::string PaneRecorder::sample(std::uint64_t timeMs) {
    const std::optional<MenuObject> menu = findMenuObject(memory, imageBase);
    const std::uintptr_t layout = menu ? menu->layout : 0u;
    if (layout == 0u) {
        currentLayout = 0u;
        return {};
    }
    if (layout != currentLayout && !startOpening(layout)) {
        return {}; // The game may still be loading it.
    }

    struct Change {
        std::uintptr_t address;
        State state;
    };
    std::vector<Change> changes;
    visitPanes(memory, layout, [&](const PaneReference& reference) {
        Pane& pane = paneAt(reference.address, reference.name);
        if (pane.rows >= MaxRowsPerPane) {
            return true;
        }
        // The game resets a position before calculating it again. Two equal reads
        // in a row leave out most of those moments.
        const std::optional<State> first = readState(reference.address);
        const std::optional<State> second = readState(reference.address);
        if (first && second && *first == *second && !(pane.saved && *pane.saved == *second)) {
            changes.push_back({reference.address, *second});
        }
        return true;
    });

    // Written at the end, when the parents are known too.
    std::string rows;
    for (const Change& change : changes) {
        Pane& pane = panes.at(change.address);
        pane.saved = change.state;
        ++pane.rows;
        rows += formatRow(timeMs, menu->state, pane, change.state);
    }
    return rows;
}

bool PaneRecorder::startOpening(std::uintptr_t layout) {
    const std::optional<std::uintptr_t> nameTable = findNameTable(memory, imageBase, layout);
    std::uint32_t count = 0u;
    if (!nameTable || !readValue(memory, *nameTable + 4u, count) || count == 0u || count > MaxComponents) {
        return false;
    }
    componentNames.clear();
    for (std::uint32_t component = 0u; component < count; ++component) {
        componentNames.push_back(readComponentName(memory, *nameTable, component));
    }
    panes.clear();
    currentLayout = layout;
    ++openingCount;
    return true;
}

std::optional<PaneRecorder::State> PaneRecorder::readState(std::uintptr_t address) const noexcept {
    State state;
    std::uintptr_t localMatrix = 0u;
    std::uintptr_t screenMatrix = 0u;
    const bool isRead = readPointer(memory, address, state.vtable) &&
                        readValue(memory, address + game::PaneParentOffset, state.parent) &&
                        readValue(memory, address + game::PaneFlagsOffset, state.flags) &&
                        readValue(memory, address + game::PaneAnchorOffset, state.anchor) &&
                        readValue(memory, address + game::PaneSizeOffset, state.size) &&
                        readValue(memory, address + game::PaneScaleOffset, state.scale) &&
                        readValue(memory, address + game::PaneScreenScaleOffset, state.screenScale) &&
                        readPointer(memory, address + game::PaneLocalMatrixOffset, localMatrix) &&
                        readPointer(memory, address + game::PaneScreenMatrixOffset, screenMatrix) &&
                        readValue(memory, localMatrix + game::MatrixTranslationOffset, state.local) &&
                        readValue(memory, screenMatrix + game::MatrixTranslationOffset, state.screen);
    return isRead ? std::optional<State>(state) : std::nullopt;
}

PaneRecorder::Pane& PaneRecorder::paneAt(std::uintptr_t address, std::uintptr_t nameAddress) {
    Pane& pane = panes[address];
    if (pane.nameAddress != nameAddress) {
        pane = Pane{};
        pane.nameAddress = nameAddress;
        pane.name = readPaneName(memory, nameAddress);
        const auto match = std::find(componentNames.begin(), componentNames.end(), pane.name);
        if (!pane.name.empty() && match != componentNames.end()) {
            pane.component = static_cast<int>(match - componentNames.begin());
        }
    }
    return pane;
}

int PaneRecorder::componentAt(std::uintptr_t address) const {
    const auto pane = panes.find(address);
    return pane == panes.end() ? -1 : pane->second.component;
}

std::string PaneRecorder::formatRow(std::uint64_t timeMs,
                                    std::int32_t menuState,
                                    const Pane& pane,
                                    const State& state) const {
    char start[80]{};
    std::snprintf(start, sizeof(start), "%d,%llu,%d,%d,", openingCount, static_cast<unsigned long long>(timeMs),
                  menuState, pane.component);
    char middle[160]{};
    std::snprintf(middle, sizeof(middle), ",%d,0x%llX,%d,0x%X,0x%02X,%d,%d", componentAt(state.parent),
                  static_cast<unsigned long long>(state.vtable - imageBase),
                  (state.flags & game::PaneHiddenFlag) == 0u ? 1 : 0, state.flags, state.anchor, state.size[0],
                  state.size[1]);
    std::string row = start + csvSafe(pane.name) + middle;
    for (const float value : {state.scale[0], state.scale[1], state.screenScale[0], state.screenScale[1], state.local[0],
                              state.local[1], state.local[2], state.screen[0], state.screen[1], state.screen[2]}) {
        char number[32]{};
        std::snprintf(number, sizeof(number), ",%.6g", static_cast<double>(value));
        row += number;
    }
    return row + "\n";
}

} // namespace nioh::statcaps::diagnostic
