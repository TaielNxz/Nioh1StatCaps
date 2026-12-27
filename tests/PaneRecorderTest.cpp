#include "FakePanel.h"
#include "TestSupport.h"
#include "diagnostic/PaneRecorder.h"

#include <algorithm>
#include <sstream>

namespace {

using namespace nioh::statcaps;
using namespace nioh::statcaps::test::fake;
using diagnostic::PaneRecorder;
using test::FakeMemory;
using test::require;

constexpr std::uintptr_t Matrices = 0x57000000u;
constexpr std::uint32_t Increase = 0x29u;
constexpr std::uint32_t Parent = 0x10u;

constexpr std::uintptr_t localOf(std::uint32_t component) { return Matrices + 0x80u * component; }
constexpr std::uintptr_t screenOf(std::uint32_t component) { return localOf(component) + 0x40u; }

struct Recording {
    FakeMemory memory = makeGame();
    PaneRecorder recorder{memory, ImageBase};

    Recording() {
        addPanel(memory);
        memory.map(Matrices, 0x80u * ComponentCount);
        for (std::uint32_t component = 0u; component < ComponentCount; ++component) {
            memory.write(paneOf(component) + 0xD0u, localOf(component));
            memory.write(paneOf(component) + 0xC8u, screenOf(component));
        }
    }
    std::vector<std::string> sample(std::uint64_t timeMs = 0u) {
        std::istringstream text(recorder.sample(timeMs));
        std::vector<std::string> rows;
        for (std::string row; std::getline(text, row);) {
            rows.push_back(row);
        }
        return rows;
    }
};

void recordsEveryPaneOnce() {
    Recording recording;
    // Offsets as literals, so a wrong constant in the layout is caught.
    recording.memory.write(paneOf(Increase) + 0xB8u, paneOf(Parent));
    recording.memory.write(paneOf(Increase) + 0xD8u, std::array<std::int16_t, 2>{60, 32});
    recording.memory.write(paneOf(Increase) + 0xDCu, std::array<float, 4>{1.0f, 2.0f, 3.0f, 4.0f});
    recording.memory.write(paneOf(Increase) + 0xF5u, std::uint8_t{0x21u});
    recording.memory.write(localOf(Increase) + 0x30u, std::array<float, 3>{-12.5f, 7.0f, 0.25f});
    recording.memory.write(screenOf(Increase) + 0x30u, std::array<float, 3>{780.0f, -173.0f, 9.0f});
    const auto rows = recording.sample(1500u);
    require(rows.size() == ComponentCount, "Every pane must be recorded");
    require(rows[Increase] == "1,1500,3,41,text_component_41,16,0x157EC78,1,0x80000,0x21,60,32,1,2,3,4,"
                              "-12.5,7,0.25,780,-173,9",
            "Wrong row: " + rows[Increase]);
    const std::string header = PaneRecorder::csvHeader();
    require(std::count(header.begin(), header.end(), ',') ==
                std::count(rows[Increase].begin(), rows[Increase].end(), ','),
            "The header does not match the rows");
    require(recording.sample().empty(), "Without changes, nothing may be recorded");
}

void recordsOnlyWhatChanges() {
    Recording recording;
    recording.sample();
    recording.memory.write(localOf(Increase) + 0x30u, -40.0f);
    require(recording.sample().size() == 1u, "A move must be recorded");
    setVisible(recording.memory, Increase, false);
    require(recording.sample().size() == 1u, "Hiding must be recorded");
    recording.memory.write(paneOf(Increase) + 0xECu, std::uint32_t{0x80050u});
    setColor(recording.memory, Increase, 0x12345678u);
    require(recording.sample().empty(), "Internal marks and colours do not matter");
}

void skipsAHalfWrittenPosition() {
    Recording recording;
    recording.sample();
    float position = 0.0f;
    recording.memory.afterRead = [&](std::uintptr_t address) {
        if (address == screenOf(Increase) + 0x30u) {
            recording.memory.write(address, ++position);
        }
    };
    require(recording.sample().empty(), "Two different reads must be discarded");
    recording.memory.afterRead = nullptr;
    require(recording.sample().size() == 1u, "The final position must be recorded");
}

void limitsAPaneThatNeverStops() {
    Recording recording;
    recording.sample();
    std::size_t rows = 0u;
    for (int frame = 0; frame < 1000; ++frame) {
        recording.memory.write(localOf(Increase) + 0x30u, static_cast<float>(frame + 1));
        rows += recording.sample().size();
    }
    require(rows + 1u == static_cast<std::size_t>(PaneRecorder::MaxRowsPerPane), "The limit was not applied");
    recording.memory.write(localOf(Parent) + 0x30u, 5.0f);
    require(recording.sample().size() == 1u, "The other panes must go on");
}

void startsAgainWithANewMenu() {
    Recording recording;
    recording.sample();
    const std::uintptr_t none = 0u;
    recording.memory.write(Menu + 0xB0u, none);
    require(recording.sample().empty() && recording.recorder.openings() == 1, "Without a menu there is nothing");
    recording.memory.write(Menu + 0xB0u, Layout);
    const auto rows = recording.sample();
    require(rows.size() == ComponentCount && rows[0].rfind("2,", 0u) == 0u, "Expected a second opening");
    recording.memory.write(Menu, std::uintptr_t{1u});
    require(recording.sample().empty(), "Another kind of menu must be ignored");
}

void survivesUnreadableMemory() {
    Recording recording;
    recording.memory.write(paneOf(Increase) + 0xD0u, std::uintptr_t{0x1234u});
    require(recording.sample().size() == ComponentCount - 1u, "Only the unreadable pane may be missing");
    Recording loading;
    loading.memory.unmap(Names);
    require(loading.sample().empty() && loading.recorder.openings() == 0, "The names are needed first");
    Recording empty;
    empty.memory.unmap(Container);
    require(empty.sample().empty(), "Without a list there is nothing");
}

void cleansTheNames() {
    Recording recording;
    recording.memory.write(paneOf(Increase) + 0x300u, std::array<char, 5>{'a', ',', '"', '\n', '\0'});
    require(recording.sample()[Increase].rfind("1,0,3,-1,a___,", 0u) == 0u, "The name could break the file");
}

} // namespace

int main() {
    return test::runTests({{"records every pane once", recordsEveryPaneOnce},
                           {"records only what changes", recordsOnlyWhatChanges},
                           {"skips a half-written position", skipsAHalfWrittenPosition},
                           {"limits a pane that never stops", limitsAPaneThatNeverStops},
                           {"starts again with a new menu", startsAgainWithANewMenu},
                           {"survives unreadable memory", survivesUnreadableMemory},
                           {"cleans the names", cleansTheNames}});
}
