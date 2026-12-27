#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>

// Nioh 1: Complete Edition 1.24.8.0 (Steam, x64). Read in game on
// 2026-12-27 with one character (stat limit 99); the 200 limit is static evidence
// only. See research/menu-subida-nivel.md in the Nioh workspace.
namespace nioh::statcaps::game {

// RVAs of global pointers in nioh.exe.
constexpr std::uintptr_t MenuManagerRva = 0x189F400u;
constexpr std::uintptr_t SaveDataRva = 0x189F408u;
constexpr std::uintptr_t DatabaseManagerRva = 0x1871720u;
constexpr std::uintptr_t PlayerSlotRva = 0x18A0490u;

// Menu::LevelUp, stored in MenuManager as an array of pointers.
constexpr std::size_t LevelUpMenuSlot = 0x15u;
constexpr std::uintptr_t LevelUpMenuVtableRva = 0x1264A90u;
constexpr std::size_t MenuStateOffset = 0x60u;
constexpr std::size_t MenuPendingLevelOffset = 0x70u;
constexpr std::size_t MenuPendingStatsOffset = 0x74u;
constexpr std::int32_t MenuStateOpening = 2; // Seen in game on 2026-12-27
constexpr std::int32_t MenuStateEditingStats = 3;
constexpr std::size_t MenuLayoutOffset = 0xB0u;

// List of the eight stats. Found statically (section 10 of the report) and checked
// in game on 2026-12-27.
constexpr std::size_t MenuStatListOffset = 0x68u;
constexpr std::uintptr_t StatListVtableRva = 0x12693C0u;
constexpr std::size_t StatListSelectionOffset = 0x10u;

// Menu::Help, the window that the level-up menu opens on top of itself. Same
// state offset. Found statically (section 7 of the research report) and checked
// in game on 2026-12-27.
constexpr std::size_t HelpMenuSlot = 0x5Au;
constexpr std::uintptr_t HelpMenuVtableRva = 0x12520A0u;

// Menu::YashiroConfirmWindow, the box that asks before levelling up. It is not
// Menu::CommonWindow, used by most game dialogs. Same state offset. Found
// statically (section 9 of the report) and checked in game on 2026-12-27.
constexpr std::size_t ConfirmMenuSlot = 0x94u;
constexpr std::uintptr_t ConfirmMenuVtableRva = 0x12A3100u;

// States of both windows. Any other value means that it is closing.
constexpr std::int32_t WindowStateClosed = 0;
constexpr std::int32_t WindowStateOpening = 1;
constexpr std::int32_t WindowStateOpen = 2;

// Confirmed level and stats in save data: nine consecutive int32 values.
constexpr std::size_t SaveLevelOffset = 0xAE5C4u;
constexpr std::size_t SaveStatsOffset = 0xAE5C8u;
constexpr std::size_t StatCount = 8u;

// Both bytes must be non-zero for the 200 limit. Otherwise it is 99 (0x8ED7F0).
constexpr std::size_t SaveStatLimitFlagAOffset = 0x169244u;
constexpr std::size_t SaveStatLimitFlagBOffset = 0x16925Au;

// Parameters derived from the confirmed stats: [player + PlayerParamsOffset].
constexpr std::size_t PlayerParamsOffset = 0x240u;

// table = [[[DatabaseManagerRva] + ResourceOffset] + ResourceDataOffset]
constexpr std::size_t LevelUpResourceOffset = 0x58u;
constexpr std::size_t ResourceDataOffset = 0x428u;
constexpr std::size_t LevelUpRowStride = 0x58u;
constexpr std::size_t LevelUpRowCount = 1000u;

// Column offsets already include the 8-byte table header, as in the game code.
constexpr std::size_t FirstColumnOffset = 0x08u;
constexpr std::size_t LastColumnOffset = 0x5Eu;
constexpr std::size_t LevelUpTableSize = FirstColumnOffset + LevelUpRowStride * LevelUpRowCount;

// Offset of a uint16 cell. The game clamps the row to the last one.
constexpr std::size_t levelUpCellOffset(std::size_t statValue, std::size_t columnOffset) {
    return columnOffset + LevelUpRowStride * std::min(statValue, LevelUpRowCount - 1u);
}

static_assert(levelUpCellOffset(LevelUpRowCount, LastColumnOffset) + sizeof(std::uint16_t) == LevelUpTableSize);

} // namespace nioh::statcaps::game
