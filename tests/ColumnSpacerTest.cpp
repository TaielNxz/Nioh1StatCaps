#include "FakePanel.h"
#include "TestSupport.h"
#include "overlay/ColumnSpacer.h"

#include <algorithm>

namespace {

using namespace nioh::statcaps;
using namespace nioh::statcaps::overlay;
using namespace nioh::statcaps::test::fake;
using test::FakeMemory;
using test::require;

struct Table {
    FakeMemory memory = makeGame();
    FakeColumnWriter writer{memory};
    std::vector<std::string> log;
    ColumnSpacer spacer{memory, writer, ImageBase, [this](const std::string& line) { log.push_back(line); }};

    Table() {
        addPanel(memory);
        addColumns(memory);
    }
    bool frame(bool isWanted, bool isGameRunning = true) {
        const bool isSpread = spacer.update(Layout, isWanted);
        if (isGameRunning) {
            applyMoves(memory);
        }
        return isSpread;
    }
    bool isAt(const std::array<float, 4>& positions) const { return columnPositions(memory) == positions; }
};

void spreadsAndPutsBack() {
    Table table;
    require(table.frame(true) && table.isAt(SpreadColumns), "The four columns must move");
    require(readFloat(table.memory, screenXOf(0x28u)) == -58.0f, "The game was not asked to apply it");
    for (int frame = 0; frame < 100; ++frame) {
        require(table.frame(true), "The columns must stay");
    }
    require(table.writer.moves == 4 && table.writer.requests == 4, "Nothing may be written again");
    require(!table.frame(false) && table.isAt(GameColumns), "The columns must return");
    table.frame(false);
    table.frame(false);
    require(table.writer.moves == 8 && table.writer.requests == 8, "Returning must happen once");
    require(table.log == std::vector<std::string>{"columns: spread", "columns: back to the game's positions"}, "Wrong log");
}

void followsTheOpeningAnimation() {
    Table table;
    for (int frame = 0; frame <= 30; ++frame) {
        table.memory.write(paneOf(ColumnParent) + 0xE4u, 0.95f + 0.002f * static_cast<float>(frame));
        applyMoves(table.memory, true);
        require(table.frame(true), "The animation must not stop it");
    }
    require(table.writer.moves == 4 && table.writer.requests == 4 && table.isAt(SpreadColumns), "Unneeded writes");
}

void recognisesColumnsAlreadySpread() {
    Table table;
    table.frame(true);
    table.spacer.reset();
    require(table.writer.moves == 4 && table.isAt(SpreadColumns), "Closing must not write");
    require(table.frame(true) && table.writer.moves == 4, "The same menu must not move twice");
    table.spacer.reset();
    require(!table.frame(false) && table.isAt(GameColumns), "It must remember how to return");
}

void startsWithANewMenu() {
    Table table;
    table.frame(true);
    table.spacer.reset();
    addColumns(table.memory); // Created again by the game
    require(!table.frame(false) && table.writer.moves == 4 && table.isAt(GameColumns), "A new menu needs no return");
    require(table.frame(true) && table.isAt(SpreadColumns), "A new menu must be spread");
}

void asksAgainIfTheRequestIsLost() {
    Table table;
    table.frame(true, false);
    for (const std::uint32_t component : ColumnGroups) {
        table.memory.write(paneOf(component) + 0xECu, std::uint32_t{0u});
    }
    table.frame(true);
    require(table.writer.moves == 4 && table.writer.requests == 8 && readFloat(table.memory, screenXOf(0x28u)) == -58.0f,
            "The request must be repeated");
}

void returnsIfTheGameDoesNotApplyIt() {
    Table table;
    int spreadFrames = 0;
    for (int frame = 0; frame < 1000; ++frame) {
        spreadFrames += table.frame(true, false) ? 1 : 0;
    }
    require(spreadFrames == 120 && table.isAt(GameColumns) && table.writer.moves == 8, "It must give up and return");
    require(table.log.size() == 1u && table.log[0].find("did not move") != std::string::npos, "Wrong log");
}

void neverWritesToUnknownColumns() {
    const auto requireNoWrites = [](const std::string& what, void (*damage)(FakeMemory&)) {
        Table table;
        damage(table.memory);
        for (int frame = 0; frame < 300; ++frame) {
            require(!table.frame(true), what);
        }
        require(table.writer.moves == 0 && table.writer.requests == 0 && table.log.size() == 1u, what);
    };
    requireNoWrites("Another class", [](FakeMemory& memory) { memory.write(paneOf(0x28u), ImageBase + 0x157EC78u); });
    requireNoWrites("Another level", [](FakeMemory& memory) { memory.write(paneOf(0x34u), ImageBase + 0x1584910u); });
    requireNoWrites("Another position", [](FakeMemory& memory) { memory.write(localXOf(0x28u), 3.0f); });
    requireNoWrites("A missing column", [](FakeMemory& memory) { memory.write(paneOf(0x28u) + 0x300u, 'X'); });
    requireNoWrites("Another layout", [](FakeMemory& memory) { memory.write(Layout, std::int32_t{1}); });
    requireNoWrites("No names", [](FakeMemory& memory) { memory.unmap(Names); });
    requireNoWrites("No positions", [](FakeMemory& memory) { memory.unmap(ColumnMatrices); });
    requireNoWrites("No parent", [](FakeMemory& memory) { memory.write(paneOf(0x28u) + 0xB8u, std::uintptr_t{0u}); });
    Table table;
    require(!table.spacer.update(0u, true) && table.writer.moves == 0, "Without a layout there is nothing");
}

void returnsIfTheGameMovesOne() {
    Table table;
    table.frame(true);
    table.memory.write(localXOf(0x1Fu), 7.0f);
    require(!table.frame(true), "The compact layout must be used");
    require(table.isAt({7.0f, 0.0f, -265.0f, -180.0f}), "Only the mod's changes may be undone");
}

void returnsAfterAWriteError() {
    Table table;
    table.writer.movesUntilFailure = 2;
    require(!table.frame(true) && table.isAt(GameColumns), "The columns already moved must return");
    require(!table.frame(true) && table.isAt(GameColumns), "An error must stop it for this menu");
    require(table.log.size() == 1u && table.log[0].find("ERROR") != std::string::npos, "Expected a single error");
    table.spacer.reset();
    require(table.frame(true) && table.isAt(SpreadColumns), "The next opening may try again");
}

void doesNothingWhenOff() {
    Table table;
    require(!table.frame(false) && table.writer.moves == 0 && table.writer.requests == 0 && table.log.empty(),
            "Off must not touch the menu");
}

} // namespace

int main() {
    return test::runTests({{"spreads and puts back", spreadsAndPutsBack},
                           {"follows the opening animation", followsTheOpeningAnimation},
                           {"recognises columns already spread", recognisesColumnsAlreadySpread},
                           {"starts with a new menu", startsWithANewMenu},
                           {"asks again if the request is lost", asksAgainIfTheRequestIsLost},
                           {"returns if the game does not apply it", returnsIfTheGameDoesNotApplyIt},
                           {"never writes to unknown columns", neverWritesToUnknownColumns},
                           {"returns if the game moves one", returnsIfTheGameMovesOne},
                           {"returns after a write error", returnsAfterAWriteError},
                           {"does nothing when off", doesNothingWhenOff}});
}
