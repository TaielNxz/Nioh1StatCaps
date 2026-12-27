#pragma once

#include "diagnostic/MemoryReader.h"
#include "game/LevelUpLayout.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace nioh::statcaps::diagnostic {

enum class CaptureStatus {
    Ok,
    MenuNotCreated,
    UnexpectedMenuObject,
    MenuNotEditingStats,
    SaveDataUnavailable,
    TableUnavailable,
    TableEmpty,
    ChangedDuringCapture
};

struct StatValues {
    std::int32_t level = 0;
    std::array<std::int32_t, game::StatCount> stats{};

    bool operator==(const StatValues& other) const noexcept {
        return level == other.level && stats == other.stats;
    }
};

// Offsets relative to [player + 0x240]. Several meanings are still unknown, so
// they are recorded by offset to be compared with the game's screen.
constexpr std::array<std::size_t, 11> ParamOffsets{
    0x9D8u, 0x9DCu, 0xAACu, 0xAB0u, 0xB24u, 0xB2Cu, 0xB4Cu, 0xB50u, 0xB54u, 0xB60u, 0xB64u};

struct StatSnapshot {
    StatValues confirmed;
    StatValues pending;
    std::int32_t statLimit = 0;
    std::optional<std::array<std::uint32_t, ParamOffsets.size()>> params;

    bool operator==(const StatSnapshot& other) const noexcept {
        return confirmed == other.confirmed && pending == other.pending &&
               statLimit == other.statLimit && params == other.params;
    }
};

constexpr std::int32_t NoSelectedStat = -1;

struct MenuStats {
    std::array<std::int32_t, game::StatCount> pending{};
    std::array<std::int32_t, game::StatCount> confirmed{};
    std::int32_t statLimit = 0;
    std::int32_t selectedStat = NoSelectedStat;
    std::uintptr_t menuLayout = 0u; // Zero if unknown
};

// The menu in any state, from before it opens until it is destroyed.
struct MenuObject {
    std::uintptr_t layout = 0u; // Zero if unknown
    std::int32_t state = 0;
};

std::optional<MenuObject> findMenuObject(const MemoryReader& memory, std::uintptr_t imageBase) noexcept;

const char* describe(CaptureStatus status) noexcept;

// Cheap enough for every frame. The confirmed stats may match the pending ones for
// an instant, while the game builds its preview.
CaptureStatus captureMenuStats(const MemoryReader& memory, std::uintptr_t imageBase, MenuStats& stats) noexcept;

// Windows that the level-up menu opens on top of itself. They darken it from the
// moment they start to open until they start to close.
enum class WindowPhase { Closed, Shown, Closing };

// Closed if the state cannot be read.
WindowPhase helpPhase(const MemoryReader& memory, std::uintptr_t imageBase) noexcept;
WindowPhase confirmPhase(const MemoryReader& memory, std::uintptr_t imageBase) noexcept;

// Succeeds only while the level-up menu is open on its eight-stat page.
CaptureStatus captureStats(const MemoryReader& memory, std::uintptr_t imageBase, StatSnapshot& snapshot);

// Copies the whole table. Reads it twice and rejects it if both copies differ.
CaptureStatus captureTable(const MemoryReader& memory, std::uintptr_t imageBase, std::vector<std::uint8_t>& table);

} // namespace nioh::statcaps::diagnostic
