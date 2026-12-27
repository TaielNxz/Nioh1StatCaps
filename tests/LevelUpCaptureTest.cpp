#include "FakeGame.h"
#include "TestSupport.h"
#include "diagnostic/CaptureReport.h"
#include "diagnostic/LevelUpCapture.h"

#include <algorithm>
#include <memory>
#include <sstream>

namespace {

using namespace nioh::statcaps;
using namespace nioh::statcaps::diagnostic;
using test::FakeMemory;
using test::require;

using namespace nioh::statcaps::test::fake;

CaptureStatus statsStatus(const FakeMemory& memory) {
    StatSnapshot snapshot;
    return captureStats(memory, ImageBase, snapshot);
}

CaptureStatus tableStatus(const FakeMemory& memory) {
    std::vector<std::uint8_t> table;
    const CaptureStatus status = captureTable(memory, ImageBase, table);
    require((status == CaptureStatus::Ok) == !table.empty(), "A failed capture must not return a table");
    return status;
}

void readsConfirmedAndPendingStats() {
    const FakeMemory memory = makeGame();
    StatSnapshot snapshot;
    require(captureStats(memory, ImageBase, snapshot) == CaptureStatus::Ok, "Capture failed");
    require(snapshot.confirmed.level == 50 && snapshot.pending.level == 51, "Wrong levels");
    require(snapshot.confirmed.stats[0] == 10 && snapshot.confirmed.stats[7] == 17, "Wrong confirmed stats");
    require(snapshot.confirmed.stats[6] == 16 && snapshot.pending.stats[6] == 17, "Wrong pending stat");
    require(snapshot.statLimit == 99, "Expected the base limit");
    require(snapshot.params && (*snapshot.params)[0] == 1234u, "Wrong parameters");
}

void raisesLimitOnlyWithBothFlags() {
    FakeMemory memory = makeGame();
    StatSnapshot snapshot;
    memory.write(SaveData + 0x169244u, std::uint8_t{1u});
    require(captureStats(memory, ImageBase, snapshot) == CaptureStatus::Ok && snapshot.statLimit == 99,
            "One flag must not raise the limit");
    memory.write(SaveData + 0x16925Au, std::uint8_t{1u});
    require(captureStats(memory, ImageBase, snapshot) == CaptureStatus::Ok && snapshot.statLimit == 200,
            "Both flags must raise the limit");
}

void readsMenuStatsEachFrame() {
    FakeMemory memory = makeGame();
    MenuStats stats;
    require(captureMenuStats(memory, ImageBase, stats) == CaptureStatus::Ok, "Capture failed");
    require(stats.pending[0] == 10 && stats.pending[6] == 17 && stats.confirmed[6] == 16 &&
                stats.statLimit == 99,
            "Wrong menu stats");
    memory.write(Menu + 0x60u, std::int32_t{0});
    require(captureMenuStats(memory, ImageBase, stats) == CaptureStatus::MenuNotEditingStats,
            "A closed menu must be rejected");
    memory = makeGame();
    memory.unmap(SaveData);
    require(captureMenuStats(memory, ImageBase, stats) == CaptureStatus::SaveDataUnavailable,
            "Missing save data must be reported");
}

void detectsWindowsOverTheMenu() {
    using PhaseReader = WindowPhase (*)(const MemoryReader&, std::uintptr_t) noexcept;
    const auto check = [](std::uintptr_t window, PhaseReader readPhase, PhaseReader readOther) {
        FakeMemory memory = makeGame();
        const auto phaseIn = [&](std::int32_t state) {
            memory.write(window + 0x60u, state);
            require(readOther(memory, ImageBase) == WindowPhase::Closed, "One window was taken for the other");
            return readPhase(memory, ImageBase);
        };
        require(phaseIn(0) == WindowPhase::Closed, "Expected closed");
        require(phaseIn(1) == WindowPhase::Shown && phaseIn(2) == WindowPhase::Shown, "Expected shown");
        require(phaseIn(3) == WindowPhase::Closing && phaseIn(4) == WindowPhase::Closing, "Expected closing");

        memory.write(window + 0x60u, std::int32_t{2});
        memory.write(window, ImageBase + 0x1264A90u);
        require(readPhase(memory, ImageBase) == WindowPhase::Closed, "Another object must be ignored");
        memory.unmap(window);
        require(readPhase(memory, ImageBase) == WindowPhase::Closed, "An unreadable window must count as closed");
    };
    check(Help, helpPhase, confirmPhase);
    check(Confirm, confirmPhase, helpPhase);
}

void ignoresClosedOrForeignMenus() {
    FakeMemory memory = makeGame();
    for (const std::int32_t state : {0, 1, 2, 4, 5, 6, 7, 8}) {
        memory.write(Menu + 0x60u, state);
        require(statsStatus(memory) == CaptureStatus::MenuNotEditingStats, "Only state 3 may be captured");
    }
    memory = makeGame();
    memory.write(Menu, ImageBase + 0x1250560u);
    require(statsStatus(memory) == CaptureStatus::UnexpectedMenuObject, "A different class must be rejected");
    memory = makeGame();
    memory.write(MenuManager + 0xA8u, std::uintptr_t{0u});
    require(statsStatus(memory) == CaptureStatus::MenuNotCreated, "An empty slot must be reported");
}

void survivesUnreadableMemory() {
    FakeMemory memory = makeGame();
    memory.unmap(Menu);
    require(statsStatus(memory) == CaptureStatus::UnexpectedMenuObject, "A freed menu must be rejected");
    memory = makeGame();
    memory.unmap(SaveData);
    require(statsStatus(memory) == CaptureStatus::SaveDataUnavailable, "Missing save data must be reported");
    memory = makeGame();
    memory.unmap(Table);
    memory.map(Table, 88007u);
    require(tableStatus(memory) == CaptureStatus::TableUnavailable, "A short table must be rejected");
    memory = makeGame();
    memory.write(DatabaseManager + 0x58u, std::uintptr_t{0u});
    require(tableStatus(memory) == CaptureStatus::TableUnavailable, "A missing resource must be reported");
    require(captureStats(FakeMemory{}, ImageBase, *std::make_unique<StatSnapshot>()) == CaptureStatus::MenuNotCreated,
            "Empty memory must be handled");
}

void keepsStatsWithoutPlayer() {
    FakeMemory memory = makeGame();
    memory.write(ImageBase + 0x18A0490u, std::uintptr_t{0u});
    StatSnapshot snapshot;
    require(captureStats(memory, ImageBase, snapshot) == CaptureStatus::Ok && !snapshot.params,
            "Parameters are optional");
}

void rejectsDataThatChanges() {
    FakeMemory memory = makeGame();
    bool changed = false;
    memory.afterRead = [&](std::uintptr_t address) {
        if (address == SaveData + 0xAE5C8u && !changed) {
            changed = true;
            memory.write(SaveData + 0xAE5C8u, std::int32_t{11});
        }
    };
    require(statsStatus(memory) == CaptureStatus::ChangedDuringCapture, "A preview must not be taken as confirmed");

    memory = makeGame();
    memory.afterRead = [&](std::uintptr_t address) {
        if (address == Table) {
            memory.write(Table + 100u, std::uint16_t{1u});
        }
    };
    require(tableStatus(memory) == CaptureStatus::ChangedDuringCapture, "A changing table must be rejected");
}

void rejectsEmptyTable() {
    FakeMemory memory = makeGame();
    memory.unmap(Table);
    memory.map(Table, 88008u);
    memory.write(Table, std::uint64_t{1000u});
    require(tableStatus(memory) == CaptureStatus::TableEmpty, "A zeroed table must be rejected");
}

void formatsEveryCell() {
    const FakeMemory memory = makeGame();
    std::vector<std::uint8_t> table;
    require(captureTable(memory, ImageBase, table) == CaptureStatus::Ok, "Capture failed");
    std::istringstream csv(formatTableCsv(table));
    std::string line;
    std::getline(csv, line);
    require(line.rfind("value,0x08,0x0A,", 0u) == 0u && line.substr(line.size() - 5u) == ",0x5E", "Wrong header");
    require(std::count(line.begin(), line.end(), ',') == 44, "Wrong column count");
    std::uint32_t row = 0u;
    while (std::getline(csv, line)) {
        std::string expected = std::to_string(row);
        for (std::uint32_t column = 0u; column < 44u; ++column) {
            expected += "," + std::to_string(row * 44u + column);
        }
        require(line == expected, "Wrong cells in row " + std::to_string(row));
        ++row;
    }
    require(row == 1000u, "Wrong row count");
    table.pop_back();
    require(formatTableCsv(table).empty(), "A table of another size must be rejected");
}

void alignsStatRowsWithHeader() {
    StatSnapshot snapshot;
    const auto commas = [](const std::string& text) { return std::count(text.begin(), text.end(), ','); };
    require(commas(formatStatsCsvRow(snapshot)) == commas(statsCsvHeader()), "Row without parameters is misaligned");
    snapshot.params.emplace();
    require(commas(formatStatsCsvRow(snapshot)) == commas(statsCsvHeader()), "Row with parameters is misaligned");
}

} // namespace

int main() {
    return test::runTests({{"reads confirmed and pending stats", readsConfirmedAndPendingStats},
                           {"raises limit only with both flags", raisesLimitOnlyWithBothFlags},
                           {"reads menu stats each frame", readsMenuStatsEachFrame},
                           {"detects windows over the menu", detectsWindowsOverTheMenu},
                           {"ignores closed or foreign menus", ignoresClosedOrForeignMenus},
                           {"survives unreadable memory", survivesUnreadableMemory},
                           {"keeps stats without player", keepsStatsWithoutPlayer},
                           {"rejects data that changes", rejectsDataThatChanges},
                           {"rejects empty table", rejectsEmptyTable},
                           {"formats every cell", formatsEveryCell},
                           {"aligns stat rows with header", alignsStatRowsWithHeader}});
}
