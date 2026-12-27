#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace nioh::statcaps::caps {

// How much of its best growth an effect still offers from a given stat value.
enum class CapBand {
    Full,     // green: at least 75 %
    Reduced,  // yellow: from 25 % to 75 %
    Minimal,  // orange: below 25 %, but still growing
    Capped    // red: no more growth up to the stat limit
};

constexpr double FullShare = 0.75;
constexpr double ReducedShare = 0.25;

// Every character starts with at least 5 points per stat. The table is flat or
// irregular below that, so lower values are treated as 5.
constexpr std::size_t FirstStatValue = 5u;

// The best growth is averaged over this many points, so that a single generous
// point does not make the rest of the curve look poor.
constexpr std::size_t BestStretchLength = 5u;

const char* describe(CapBand band) noexcept;

// Growth of one effect with one stat, from FirstStatValue to the stat limit.
class CapCurve {
public:
    // values[v] is the effect granted by v points and must cover statLimit.
    // An incomplete input produces a curve that is not valid.
    CapCurve(const std::vector<std::uint16_t>& values, std::size_t statLimit);

    bool isValid() const noexcept { return !bands.empty(); }

    // Band for the points still to be spent from this value. Never improves as
    // the value rises. Capped at or above the limit.
    CapBand bandAt(std::size_t statValue) const noexcept;

    // Exact change the next point would bring. Zero does not imply Capped: some
    // effects only grow every few points.
    int nextPointGain(std::size_t statValue) const noexcept;

    // Exact change that raising the stat from one value to another brings.
    int gainBetween(std::size_t from, std::size_t to) const noexcept;

    // First higher value with a worse band, or the limit if there is none.
    std::size_t bandEndsAt(std::size_t statValue) const noexcept;

private:
    std::size_t indexOf(std::size_t statValue) const noexcept;

    std::size_t limit = 0u;
    std::vector<CapBand> bands;
    std::vector<int> gains;
};

} // namespace nioh::statcaps::caps
