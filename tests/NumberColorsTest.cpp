#include "FakePanel.h"
#include "TestSupport.h"
#include "overlay/NumberColors.h"

#include <algorithm>

namespace {

using namespace nioh::statcaps;
using namespace nioh::statcaps::overlay;
using namespace nioh::statcaps::test::fake;
using caps::CapBand;
using caps::Effect;
using test::FakeMemory;
using test::require;

constexpr std::uint32_t Red = 0xFF6464FFu;
constexpr std::uint32_t Green = 0xFF66F04Bu;

struct Panel {
    FakeMemory memory = makeGame();
    FakeColorWriter writer{memory};
    std::vector<std::string> log;
    NumberColors colors{memory, writer, ImageBase, [this](const std::string& line) { log.push_back(line); }};
    NumberColors::EffectTints tints;
    std::array<bool, caps::EffectCount> capped{};

    Panel() { addPanel(memory); }

    void show(std::uint32_t row, bool hasIncrease) {
        setVisible(memory, 0x6Bu + row, hasIncrease);
        setVisible(memory, 0x81u + row, hasIncrease);
    }
    void paint(Effect effect, std::uint32_t tint) {
        tints[static_cast<std::size_t>(effect)] = tint;
        capped[static_cast<std::size_t>(effect)] = tint == Red;
        colors.update(Layout, tints, capped);
    }
    void clear() {
        tints = {};
        capped = {};
        colors.update(Layout, tints, capped);
    }
    bool isUntouched() const {
        for (std::uint32_t component = 0u; component < ComponentCount; ++component) {
            const bool isIncrease = component >= 0x81u && component <= 0x95u;
            if (colorOf(memory, component) != (isIncrease ? Blue : White)) {
                return false;
            }
        }
        return true;
    }
    bool hasLogged(const std::string& text) const {
        return std::any_of(log.begin(), log.end(), [&](const auto& line) { return line.find(text) != line.npos; });
    }
};

// Rows as literals, so a wrong constant in the layout is caught.
void colorsTheRowOfEachEffect() {
    const std::pair<Effect, std::uint32_t> rows[]{
        {Effect::Life, 0u},           {Effect::Ki, 1u},          {Effect::EquipWeight, 2u},
        {Effect::KiPulse, 9u},        {Effect::NinjutsuPower, 11u}, {Effect::NinjutsuCapacity, 12u},
        {Effect::OnmyoPower, 14u},    {Effect::OnmyoCapacity, 15u}, {Effect::GuardianSpiritBond, 17u},
        {Effect::YokaiRealmResistance, 20u}};
    for (const auto& [effect, row] : rows) {
        Panel panel;
        panel.show(row, true);
        panel.paint(effect, Green);
        require(colorOf(panel.memory, 0x6Bu + row) == Green && colorOf(panel.memory, 0x81u + row) == Green,
                std::string("Wrong row for ") + caps::describe(effect));
        require(panel.writer.writes == 2, "Only the new value and the increase may change");
        panel.clear();
        require(panel.isUntouched(), "The colours were not restored");
    }
}

void marksACappedEffectThatDoesNotRise() {
    Panel panel;
    panel.paint(Effect::OnmyoCapacity, Green);
    require(panel.isUntouched(), "Without an increase, only red has something to say");
    panel.paint(Effect::OnmyoCapacity, Red);
    require(colorOf(panel.memory, 0x64u) == Red && panel.writer.writes == 1, "The current value must turn red");
    panel.show(15u, true);
    panel.paint(Effect::OnmyoCapacity, Red);
    require(colorOf(panel.memory, 0x64u) == White && colorOf(panel.memory, 0x7Au) == Red,
            "With an increase, the current value stays white");
}

void writesOnlyWhenNeeded() {
    Panel panel;
    panel.show(0u, true);
    for (int frame = 0; frame < 100; ++frame) {
        panel.paint(Effect::Life, Green);
    }
    require(panel.writer.writes == 2, "The same colour must not be written again");
    panel.paint(Effect::Life, Red);
    panel.clear();
    require(panel.isUntouched() && panel.writer.writes == 6, "Changing colour must keep the original");
}

void keepsTheOpacity() {
    Panel panel;
    panel.show(0u, true);
    setColor(panel.memory, 0x6Bu, 0x40FFFFFFu);
    panel.paint(Effect::Life, Green);
    require(colorOf(panel.memory, 0x6Bu) == 0x4066F04Bu, "The opacity belongs to the game");
}

void respectsTheGameChanges() {
    Panel panel;
    panel.show(0u, true);
    panel.paint(Effect::Life, Green);
    setColor(panel.memory, 0x6Bu, 0xFF112233u);
    panel.paint(Effect::Life, Green);
    require(colorOf(panel.memory, 0x6Bu) == Green && panel.hasLogged("the game changed"), "Expected the tint again");
    panel.clear();
    require(colorOf(panel.memory, 0x6Bu) == 0xFF112233u, "The latest colour of the game must return");
}

void neverWritesToUnknownTexts() {
    const auto requireNoWrites = [](const char* what, void (*damage)(FakeMemory&)) {
        Panel panel;
        panel.show(0u, true);
        damage(panel.memory);
        for (int frame = 0; frame < 300; ++frame) {
            panel.paint(Effect::Life, Green);
        }
        require(panel.writer.writes == 0 && panel.log.size() == 1u, what);
    };
    requireNoWrites("Another class", [](FakeMemory& memory) { memory.write(paneOf(0x95u), ImageBase + 0x157EC80u); });
    requireNoWrites("A missing text", [](FakeMemory& memory) { memory.write(paneOf(0x95u) + 0x300u, 'X'); });
    requireNoWrites("Another layout", [](FakeMemory& memory) { memory.write(Layout, std::int32_t{1}); });
    requireNoWrites("No layout", [](FakeMemory& memory) { memory.unmap(Layout); });
    requireNoWrites("No names", [](FakeMemory& memory) { memory.unmap(Names); });
    requireNoWrites("An endless list", [](FakeMemory& memory) {
        memory.write(paneOf(0x95u) + 0x300u, 'X');
        memory.write(Nodes + 0x20u * (ComponentCount - 1u) + 8u, Nodes);
    });
}

void stopsWhenATextIsReplaced() {
    Panel panel;
    panel.show(0u, true);
    panel.paint(Effect::Life, Green);
    panel.memory.write(paneOf(0x55u), std::uintptr_t{0x1234u});
    panel.paint(Effect::Life, Red);
    require(colorOf(panel.memory, 0x6Bu) == Green && panel.writer.writes == 2, "Nothing may be written in doubt");
}

void restoresAfterReopening() {
    Panel panel;
    panel.show(0u, true);
    panel.paint(Effect::Life, Green);
    panel.colors.reset();
    require(panel.writer.writes == 2, "Closing must not write");
    panel.clear();
    require(panel.isUntouched(), "The same texts must recover their colours");

    panel.paint(Effect::Life, Green);
    panel.colors.reset();
    setColor(panel.memory, 0x6Bu, White);
    setColor(panel.memory, 0x81u, Blue);
    const int writes = panel.writer.writes;
    panel.clear();
    require(panel.isUntouched() && panel.writer.writes == writes && !panel.hasLogged("the game changed"),
            "New texts must be left alone");
}

void survivesWriteErrors() {
    Panel panel;
    panel.show(0u, true);
    panel.writer.isBroken = true;
    panel.paint(Effect::Life, Green);
    panel.paint(Effect::Life, Green);
    require(panel.isUntouched() && panel.hasLogged("ERROR") && panel.log.size() == 2u, "Expected a single error");
}

void choosesTheBand() {
    std::vector<caps::CapCurve> curves;
    // Onmyo power: Magic is capped from 20 points and Spirit always grows.
    for (const caps::EffectSource& source : caps::EffectSources) {
        std::vector<std::uint16_t> values(100u);
        for (std::size_t value = 0u; value < values.size(); ++value) {
            const std::size_t growth = source.stat == caps::Stat::Magic ? std::min<std::size_t>(value, 20u) : value;
            values[value] = static_cast<std::uint16_t>(growth * 4u);
        }
        curves.emplace_back(values, 99u);
    }
    diagnostic::MenuStats stats;
    stats.confirmed.fill(10);
    stats.pending.fill(10);
    stats.statLimit = 99;
    const auto band = [&](std::int32_t selected, Effect effect) {
        stats.selectedStat = selected;
        return bandsOfRaisedStats(curves, stats, stats.confirmed)[static_cast<std::size_t>(effect)];
    };
    require(!band(6, Effect::OnmyoPower), "Nothing is raised");
    stats.pending[6] = 30;
    require(band(7, Effect::OnmyoPower) == CapBand::Capped, "An unraised selection must not decide");
    stats.pending[7] = 30;
    require(band(6, Effect::OnmyoPower) == CapBand::Capped, "Magic is selected");
    require(band(7, Effect::OnmyoPower) == CapBand::Full, "Spirit is selected");
    require(band(0, Effect::OnmyoPower) == CapBand::Capped, "Otherwise, the worst");
    require(band(-1, Effect::GuardianSpiritBond) == CapBand::Full && !band(-1, Effect::Life), "Wrong effects");
}

void readsTheSelection() {
    FakeMemory memory = makeGame();
    diagnostic::MenuStats stats;
    require(diagnostic::captureMenuStats(memory, ImageBase, stats) == diagnostic::CaptureStatus::Ok &&
                stats.selectedStat == diagnostic::NoSelectedStat && stats.menuLayout == 0u,
            "The selection must be optional");
    addPanel(memory);
    diagnostic::captureMenuStats(memory, ImageBase, stats);
    require(stats.selectedStat == 6 && stats.menuLayout == Layout, "Wrong selection");
    memory.write(StatList, std::uintptr_t{1u});
    diagnostic::captureMenuStats(memory, ImageBase, stats);
    require(stats.selectedStat == diagnostic::NoSelectedStat, "Another kind of list must be ignored");
}

} // namespace

int main() {
    return test::runTests({{"colors the row of each effect", colorsTheRowOfEachEffect},
                           {"marks a capped effect that does not rise", marksACappedEffectThatDoesNotRise},
                           {"writes only when needed", writesOnlyWhenNeeded},
                           {"keeps the opacity", keepsTheOpacity},
                           {"respects the game changes", respectsTheGameChanges},
                           {"never writes to unknown texts", neverWritesToUnknownTexts},
                           {"stops when a text is replaced", stopsWhenATextIsReplaced},
                           {"restores after reopening", restoresAfterReopening},
                           {"survives write errors", survivesWriteErrors},
                           {"chooses the band", choosesTheBand},
                           {"reads the selection", readsTheSelection}});
}
