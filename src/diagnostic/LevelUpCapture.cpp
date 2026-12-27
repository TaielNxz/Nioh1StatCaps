#include "diagnostic/LevelUpCapture.h"

#include <algorithm>
#include <utility>

namespace nioh::statcaps::diagnostic {

namespace {

CaptureStatus findEditingMenu(const MemoryReader& memory, std::uintptr_t imageBase, std::uintptr_t& menu) noexcept {
    std::uintptr_t menuManager = 0u;
    if (!readPointer(memory, imageBase + game::MenuManagerRva, menuManager) ||
        !readPointer(memory, menuManager + game::LevelUpMenuSlot * sizeof(std::uintptr_t), menu)) {
        return CaptureStatus::MenuNotCreated;
    }

    std::uintptr_t vtable = 0u;
    if (!readPointer(memory, menu, vtable) || vtable != imageBase + game::LevelUpMenuVtableRva) {
        return CaptureStatus::UnexpectedMenuObject;
    }

    std::int32_t state = 0;
    if (!readValue(memory, menu + game::MenuStateOffset, state) || state != game::MenuStateEditingStats) {
        return CaptureStatus::MenuNotEditingStats;
    }
    return CaptureStatus::Ok;
}

bool readStatValues(const MemoryReader& memory,
                    std::uintptr_t levelAddress,
                    std::uintptr_t statsAddress,
                    StatValues& values) noexcept {
    return readValue(memory, levelAddress, values.level) && readValue(memory, statsAddress, values.stats);
}

std::optional<std::array<std::uint32_t, ParamOffsets.size()>> readParams(const MemoryReader& memory,
                                                                         std::uintptr_t imageBase) noexcept {
    std::uintptr_t player = 0u;
    std::uintptr_t params = 0u;
    if (!readPointer(memory, imageBase + game::PlayerSlotRva, player) ||
        !readPointer(memory, player + game::PlayerParamsOffset, params)) {
        return std::nullopt;
    }

    std::array<std::uint32_t, ParamOffsets.size()> values{};
    for (std::size_t index = 0u; index < ParamOffsets.size(); ++index) {
        if (!readValue(memory, params + ParamOffsets[index], values[index])) {
            return std::nullopt;
        }
    }
    return values;
}

bool readStatLimit(const MemoryReader& memory, std::uintptr_t saveData, std::int32_t& statLimit) noexcept {
    std::uint8_t flagA = 0u;
    std::uint8_t flagB = 0u;
    if (!readValue(memory, saveData + game::SaveStatLimitFlagAOffset, flagA) ||
        !readValue(memory, saveData + game::SaveStatLimitFlagBOffset, flagB)) {
        return false;
    }
    statLimit = flagA != 0u && flagB != 0u ? 200 : 99;
    return true;
}

CaptureStatus readStatsOnce(const MemoryReader& memory, std::uintptr_t imageBase, StatSnapshot& snapshot) {
    std::uintptr_t menu = 0u;
    const CaptureStatus menuStatus = findEditingMenu(memory, imageBase, menu);
    if (menuStatus != CaptureStatus::Ok) {
        return menuStatus;
    }
    if (!readStatValues(memory, menu + game::MenuPendingLevelOffset, menu + game::MenuPendingStatsOffset,
                        snapshot.pending)) {
        return CaptureStatus::MenuNotEditingStats;
    }

    std::uintptr_t saveData = 0u;
    if (!readPointer(memory, imageBase + game::SaveDataRva, saveData) ||
        !readStatValues(memory, saveData + game::SaveLevelOffset, saveData + game::SaveStatsOffset,
                        snapshot.confirmed) ||
        !readStatLimit(memory, saveData, snapshot.statLimit)) {
        return CaptureStatus::SaveDataUnavailable;
    }

    snapshot.params = readParams(memory, imageBase);
    return CaptureStatus::Ok;
}

// Optional: the caps do not depend on the selection.
std::int32_t readSelectedStat(const MemoryReader& memory, std::uintptr_t imageBase, std::uintptr_t menu) noexcept {
    std::uintptr_t list = 0u;
    std::uintptr_t vtable = 0u;
    std::int32_t selected = NoSelectedStat;
    const bool isRead = readPointer(memory, menu + game::MenuStatListOffset, list) &&
                        readPointer(memory, list, vtable) && vtable == imageBase + game::StatListVtableRva &&
                        readValue(memory, list + game::StatListSelectionOffset, selected);
    return isRead ? selected : NoSelectedStat;
}

WindowPhase readWindowPhase(const MemoryReader& memory,
                            std::uintptr_t imageBase,
                            std::size_t slot,
                            std::uintptr_t vtableRva) noexcept {
    std::uintptr_t menuManager = 0u;
    std::uintptr_t window = 0u;
    std::uintptr_t vtable = 0u;
    std::int32_t state = game::WindowStateClosed;
    if (!readPointer(memory, imageBase + game::MenuManagerRva, menuManager) ||
        !readPointer(memory, menuManager + slot * sizeof(std::uintptr_t), window) ||
        !readPointer(memory, window, vtable) || vtable != imageBase + vtableRva ||
        !readValue(memory, window + game::MenuStateOffset, state) || state == game::WindowStateClosed) {
        return WindowPhase::Closed;
    }
    return state == game::WindowStateOpening || state == game::WindowStateOpen ? WindowPhase::Shown
                                                                              : WindowPhase::Closing;
}

} // namespace

std::optional<MenuObject> findMenuObject(const MemoryReader& memory, std::uintptr_t imageBase) noexcept {
    std::uintptr_t menuManager = 0u;
    std::uintptr_t menu = 0u;
    std::uintptr_t vtable = 0u;
    MenuObject object;
    if (!readPointer(memory, imageBase + game::MenuManagerRva, menuManager) ||
        !readPointer(memory, menuManager + game::LevelUpMenuSlot * sizeof(std::uintptr_t), menu) ||
        !readPointer(memory, menu, vtable) || vtable != imageBase + game::LevelUpMenuVtableRva ||
        !readValue(memory, menu + game::MenuStateOffset, object.state)) {
        return std::nullopt;
    }
    if (!readValue(memory, menu + game::MenuLayoutOffset, object.layout)) {
        object.layout = 0u;
    }
    return object;
}

const char* describe(CaptureStatus status) noexcept {
    switch (status) {
    case CaptureStatus::Ok:
        return "ok";
    case CaptureStatus::MenuNotCreated:
        return "level-up menu not created";
    case CaptureStatus::UnexpectedMenuObject:
        return "menu slot holds an unexpected object";
    case CaptureStatus::MenuNotEditingStats:
        return "level-up menu not on the stat page";
    case CaptureStatus::SaveDataUnavailable:
        return "save data unavailable";
    case CaptureStatus::TableUnavailable:
        return "level-up table unavailable";
    case CaptureStatus::TableEmpty:
        return "level-up table is empty";
    case CaptureStatus::ChangedDuringCapture:
        return "data changed during capture";
    }
    return "unknown";
}

CaptureStatus captureMenuStats(const MemoryReader& memory, std::uintptr_t imageBase, MenuStats& stats) noexcept {
    std::uintptr_t menu = 0u;
    const CaptureStatus menuStatus = findEditingMenu(memory, imageBase, menu);
    if (menuStatus != CaptureStatus::Ok) {
        return menuStatus;
    }
    if (!readValue(memory, menu + game::MenuPendingStatsOffset, stats.pending)) {
        return CaptureStatus::MenuNotEditingStats;
    }
    std::uintptr_t saveData = 0u;
    if (!readPointer(memory, imageBase + game::SaveDataRva, saveData) ||
        !readValue(memory, saveData + game::SaveStatsOffset, stats.confirmed) ||
        !readStatLimit(memory, saveData, stats.statLimit)) {
        return CaptureStatus::SaveDataUnavailable;
    }
    stats.selectedStat = readSelectedStat(memory, imageBase, menu);
    if (!readValue(memory, menu + game::MenuLayoutOffset, stats.menuLayout)) {
        stats.menuLayout = 0u;
    }
    return CaptureStatus::Ok;
}

WindowPhase helpPhase(const MemoryReader& memory, std::uintptr_t imageBase) noexcept {
    return readWindowPhase(memory, imageBase, game::HelpMenuSlot, game::HelpMenuVtableRva);
}

WindowPhase confirmPhase(const MemoryReader& memory, std::uintptr_t imageBase) noexcept {
    return readWindowPhase(memory, imageBase, game::ConfirmMenuSlot, game::ConfirmMenuVtableRva);
}

CaptureStatus captureStats(const MemoryReader& memory, std::uintptr_t imageBase, StatSnapshot& snapshot) {
    // The game briefly writes the pending stats over the confirmed ones to build
    // its preview, so two equal reads are required before trusting the values.
    StatSnapshot first;
    StatSnapshot second;
    CaptureStatus status = readStatsOnce(memory, imageBase, first);
    if (status == CaptureStatus::Ok) {
        status = readStatsOnce(memory, imageBase, second);
    }
    if (status != CaptureStatus::Ok) {
        return status;
    }
    if (!(first == second)) {
        return CaptureStatus::ChangedDuringCapture;
    }
    snapshot = first;
    return CaptureStatus::Ok;
}

CaptureStatus captureTable(const MemoryReader& memory, std::uintptr_t imageBase, std::vector<std::uint8_t>& table) {
    std::uintptr_t manager = 0u;
    std::uintptr_t resource = 0u;
    std::uintptr_t data = 0u;
    if (!readPointer(memory, imageBase + game::DatabaseManagerRva, manager) ||
        !readPointer(memory, manager + game::LevelUpResourceOffset, resource) ||
        !readPointer(memory, resource + game::ResourceDataOffset, data)) {
        return CaptureStatus::TableUnavailable;
    }

    std::vector<std::uint8_t> first(game::LevelUpTableSize);
    std::vector<std::uint8_t> second(game::LevelUpTableSize);
    if (!memory.read(data, first.data(), first.size()) || !memory.read(data, second.data(), second.size())) {
        return CaptureStatus::TableUnavailable;
    }
    if (first != second) {
        return CaptureStatus::ChangedDuringCapture;
    }
    const auto isZero = [](std::uint8_t byte) { return byte == 0u; };
    if (std::all_of(first.begin() + game::FirstColumnOffset, first.end(), isZero)) {
        return CaptureStatus::TableEmpty;
    }
    table = std::move(first);
    return CaptureStatus::Ok;
}

} // namespace nioh::statcaps::diagnostic
