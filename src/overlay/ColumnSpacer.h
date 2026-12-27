#pragma once

#include "diagnostic/MemoryReader.h"
#include "diagnostic/MenuPanes.h"
#include "game/PanelLayout.h"

#include <array>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <string>

namespace nioh::statcaps::overlay {

// Moves a column or a number of the menu. With TextColorWriter, the only things that the
// mod may change in the game's memory.
class ColumnWriter {
public:
    virtual ~ColumnWriter() = default;

    // Changes the horizontal position and asks the game to apply it.
    virtual bool move(std::uintptr_t positionAddress, std::uintptr_t flagsAddress, float x) const noexcept = 0;

    // Asks again, in case the game overwrote the request.
    virtual bool requestUpdate(std::uintptr_t flagsAddress) const noexcept = 0;
};

// Moves the new values and the increases to make room for the icons, and puts them
// back. Either all of them are where expected or none is moved.
class ColumnSpacer {
public:
    using Log = std::function<void(const std::string&)>;

    ColumnSpacer(const diagnostic::MemoryReader& memoryReader,
                 const ColumnWriter& columnWriter,
                 std::uintptr_t gameImageBase,
                 Log logWriter);

    // True if the columns are spread. Call it on every frame from the moment the
    // menu starts to open, so that they do not jump once it is visible.
    bool update(std::uintptr_t menuLayout, bool isWanted);

    // For when the menu is gone: its columns may be too, so nothing is written.
    void reset() noexcept;

private:
    struct Column {
        std::uintptr_t positionAddress = 0u;
        std::uintptr_t flagsAddress = 0u;
        float x = 0.0f;
        bool isApplied = false; // The position on screen matches
    };
    using Panes = std::array<diagnostic::PaneReference, game::MovablePanes.size()>;

    bool prepare(std::uintptr_t menuLayout);
    std::optional<Panes> findPanes(std::uintptr_t menuLayout) const;
    std::optional<Column> read(std::size_t index) const noexcept;
    void giveUp(const std::string& reason);
    void report(const std::string& message);

    const diagnostic::MemoryReader& memory;
    const ColumnWriter& writer;
    std::uintptr_t imageBase;
    Log log;

    std::optional<Panes> panes;
    std::optional<std::uintptr_t> panesLayout;
    int attemptsLeft = 0;
    int framesUntilRetry = 0;
    int framesNotApplied = 0;
    bool hasMoved = false; // Columns may still be spread
    std::map<std::string, bool> reported;
};

} // namespace nioh::statcaps::overlay
