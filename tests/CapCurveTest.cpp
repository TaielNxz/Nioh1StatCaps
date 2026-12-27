#include "TestSupport.h"
#include "caps/CapCurve.h"
#include "caps/EffectCatalog.h"
#include "game/LevelUpLayout.h"

#include <set>
#include <utility>

// Every curve here is invented. Game data must not be added to the repository.
namespace {

using namespace nioh::statcaps;
using namespace nioh::statcaps::caps;
using test::require;

// Each segment is {last value it reaches, gain per point}.
std::vector<std::uint16_t> makeValues(const std::vector<std::pair<std::size_t, int>>& segments) {
    std::vector<std::uint16_t> values(FirstStatValue + 1u, 100u);
    for (const auto& [end, gain] : segments) {
        while (values.size() <= end) {
            values.push_back(static_cast<std::uint16_t>(values.back() + gain));
        }
    }
    return values;
}

void requireBand(const CapCurve& curve, std::size_t value, CapBand expected) {
    require(curve.bandAt(value) == expected,
            "At " + std::to_string(value) + ": " + describe(curve.bandAt(value)) + ", expected " + describe(expected));
}

void classifiesTheFourBands() {
    const CapCurve curve(makeValues({{20u, 8}, {40u, 4}, {60u, 1}, {99u, 0}}), 99u);
    requireBand(curve, 5u, CapBand::Full);
    requireBand(curve, 19u, CapBand::Full);
    requireBand(curve, 20u, CapBand::Reduced);
    requireBand(curve, 39u, CapBand::Reduced);
    requireBand(curve, 40u, CapBand::Minimal);
    requireBand(curve, 59u, CapBand::Minimal);
    requireBand(curve, 60u, CapBand::Capped);
    requireBand(curve, 98u, CapBand::Capped);
    require(curve.bandEndsAt(5u) == 20u && curve.bandEndsAt(20u) == 40u && curve.bandEndsAt(59u) == 60u &&
                curve.bandEndsAt(60u) == 99u,
            "Wrong band ends");
}

void includesExactThresholds() {
    const CapCurve curve(makeValues({{20u, 100}, {30u, 75}, {40u, 74}, {50u, 25}, {99u, 24}}), 99u);
    requireBand(curve, 20u, CapBand::Full);
    requireBand(curve, 30u, CapBand::Reduced);
    requireBand(curve, 40u, CapBand::Reduced);
    requireBand(curve, 50u, CapBand::Minimal);
}

void addsTheGainOfARaise() {
    const CapCurve curve(makeValues({{20u, 8}, {40u, 4}, {99u, 0}}), 99u);
    require(curve.gainBetween(5u, 20u) == 120 && curve.gainBetween(19u, 21u) == 12, "Wrong sum");
    require(curve.gainBetween(40u, 99u) == 0 && curve.gainBetween(10u, 10u) == 0, "Nothing is gained there");
    require(curve.gainBetween(0u, 6u) == 8 && curve.gainBetween(39u, 500u) == 4, "Values outside the curve");
    require(curve.gainBetween(30u, 10u) == 0 && CapCurve({}, 99u).gainBetween(5u, 50u) == 0, "Invalid ranges");
}

void doesNotMistakeAPauseForACap() {
    std::vector<std::uint16_t> values = makeValues({{20u, 2}});
    while (values.size() <= 99u) {
        values.push_back(static_cast<std::uint16_t>(values.back() + (values.size() % 2u == 0u ? 1 : 0)));
    }
    const CapCurve curve(values, 99u);
    require(curve.nextPointGain(22u) == 0, "The test needs a point without growth");
    requireBand(curve, 22u, CapBand::Reduced);
    requireBand(curve, 23u, CapBand::Reduced);
}

void ignoresRoundingNoise() {
    std::vector<std::uint16_t> values = makeValues({{20u, 6}});
    while (values.size() <= 99u) {
        values.push_back(static_cast<std::uint16_t>(values.back() + (values.size() % 2u == 0u ? 5 : 4)));
    }
    const CapCurve curve(values, 99u);
    for (std::size_t value = 5u; value < 98u; ++value) {
        requireBand(curve, value, CapBand::Full);
    }
}

void toleratesASingleGenerousPoint() {
    const CapCurve curve(makeValues({{6u, 14}, {99u, 10}}), 99u);
    requireBand(curve, 50u, CapBand::Full);
}

void dependsOnTheLimit() {
    const std::vector<std::uint16_t> values = makeValues({{30u, 1}, {99u, 0}, {100u, 1}, {200u, 0}});
    requireBand(CapCurve(values, 99u), 30u, CapBand::Capped);
    const CapCurve extended(values, 200u);
    requireBand(extended, 30u, CapBand::Minimal);
    requireBand(extended, 99u, CapBand::Minimal);
    requireBand(extended, 100u, CapBand::Capped);
}

void handlesTheEdges() {
    const CapCurve curve(makeValues({{99u, 3}}), 99u);
    requireBand(curve, 0u, CapBand::Full);
    requireBand(curve, 98u, CapBand::Full);
    requireBand(curve, 99u, CapBand::Capped);
    requireBand(curve, 5000u, CapBand::Capped);
    require(curve.nextPointGain(98u) == 3 && curve.nextPointGain(99u) == 0, "Wrong gain at the limit");
    require(curve.bandEndsAt(5u) == 99u && curve.bandEndsAt(5000u) == 99u, "Wrong end at the limit");
    requireBand(CapCurve(makeValues({{99u, 0}}), 99u), 5u, CapBand::Capped);
}

void rejectsIncompleteInput() {
    const std::vector<std::uint16_t> values = makeValues({{98u, 1}});
    require(!CapCurve(values, 99u).isValid() && CapCurve(values, 98u).isValid(), "Values must cover the limit");
    require(!CapCurve(values, 5u).isValid() && !CapCurve({}, 0u).isValid(), "The limit must allow growth");
    requireBand(CapCurve({}, 99u), 10u, CapBand::Capped);
}

void readsItsOwnColumn() {
    for (const EffectSource& source : EffectSources) {
        std::vector<std::uint8_t> table(game::LevelUpTableSize);
        for (std::size_t value = 0u; value < game::LevelUpRowCount; ++value) {
            const auto cell = static_cast<std::uint16_t>(value * 2u);
            std::memcpy(table.data() + game::levelUpCellOffset(value, source.columnOffset), &cell, sizeof(cell));
        }
        for (const EffectSource& other : EffectSources) {
            const CapCurve curve = makeCurve(table, other, 200u);
            const bool isSame = other.columnOffset == source.columnOffset;
            require(curve.isValid() && curve.nextPointGain(50u) == (isSame ? 2 : 0), "Read from another column");
        }
        table.pop_back();
        require(!makeCurve(table, source, 99u).isValid(), "A table of another size must be rejected");
    }
}

void listsEachColumnOnce() {
    std::set<std::size_t> columns;
    std::set<std::pair<Stat, Effect>> pairs;
    for (const EffectSource& source : EffectSources) {
        columns.insert(source.columnOffset);
        pairs.insert({source.stat, source.effect});
    }
    require(columns.size() == EffectSources.size() && pairs.size() == EffectSources.size(), "Repeated effect source");
}

} // namespace

int main() {
    return test::runTests({{"classifies the four bands", classifiesTheFourBands},
                           {"includes exact thresholds", includesExactThresholds},
                           {"adds the gain of a raise", addsTheGainOfARaise},
                           {"does not mistake a pause for a cap", doesNotMistakeAPauseForACap},
                           {"ignores rounding noise", ignoresRoundingNoise},
                           {"tolerates a single generous point", toleratesASingleGenerousPoint},
                           {"depends on the limit", dependsOnTheLimit},
                           {"handles the edges", handlesTheEdges},
                           {"rejects incomplete input", rejectsIncompleteInput},
                           {"reads its own column", readsItsOwnColumn},
                           {"lists each column once", listsEachColumnOnce}});
}
