#include "caps/CapCurve.h"

#include <algorithm>
#include <numeric>

namespace nioh::statcaps::caps {

namespace {

// Growth per point. An increase that needs several points is spread over them,
// so an effect that gains 1 every two points has a steady rate of 0.5.
std::vector<double> spreadGrowth(const std::vector<int>& gains) {
    std::vector<double> rates(gains.size(), 0.0);
    std::size_t stepStart = 0u;
    for (std::size_t index = 0u; index < gains.size(); ++index) {
        if (gains[index] <= 0) {
            continue;
        }
        const double rate = static_cast<double>(gains[index]) / static_cast<double>(index + 1u - stepStart);
        std::fill(rates.begin() + stepStart, rates.begin() + index + 1u, rate);
        stepStart = index + 1u;
    }
    return rates;
}

double bestStretch(const std::vector<double>& rates) {
    const std::size_t length = std::min(BestStretchLength, rates.size());
    double best = 0.0;
    for (std::size_t start = 0u; start + length <= rates.size(); ++start) {
        double sum = 0.0;
        for (std::size_t index = start; index < start + length; ++index) {
            sum += rates[index];
        }
        best = std::max(best, sum / static_cast<double>(length));
    }
    return best;
}

CapBand classify(double rate, double best) noexcept {
    if (rate <= 0.0) {
        return CapBand::Capped;
    }
    if (rate >= best * FullShare) {
        return CapBand::Full;
    }
    return rate >= best * ReducedShare ? CapBand::Reduced : CapBand::Minimal;
}

} // namespace

const char* describe(CapBand band) noexcept {
    switch (band) {
    case CapBand::Full:
        return "full";
    case CapBand::Reduced:
        return "reduced";
    case CapBand::Minimal:
        return "minimal";
    case CapBand::Capped:
        return "capped";
    }
    return "unknown";
}

CapCurve::CapCurve(const std::vector<std::uint16_t>& values, std::size_t statLimit) {
    if (statLimit <= FirstStatValue || values.size() <= statLimit) {
        return;
    }

    limit = statLimit;
    for (std::size_t value = FirstStatValue; value < limit; ++value) {
        gains.push_back(static_cast<int>(values[value + 1u]) - static_cast<int>(values[value]));
    }

    const std::vector<double> rates = spreadGrowth(gains);
    const double best = bestStretch(rates);
    bands.assign(rates.size(), CapBand::Capped);
    // Walking back from the limit keeps the best rate still ahead. Integer
    // rounding (5, 4, 5, 4...) therefore cannot make the colour flicker.
    double ahead = 0.0;
    for (std::size_t index = rates.size(); index-- > 0u;) {
        ahead = std::max(ahead, rates[index]);
        bands[index] = classify(ahead, best);
    }
}

std::size_t CapCurve::indexOf(std::size_t statValue) const noexcept {
    return std::max(statValue, FirstStatValue) - FirstStatValue;
}

CapBand CapCurve::bandAt(std::size_t statValue) const noexcept {
    const std::size_t index = indexOf(statValue);
    return index < bands.size() ? bands[index] : CapBand::Capped;
}

int CapCurve::nextPointGain(std::size_t statValue) const noexcept {
    const std::size_t index = indexOf(statValue);
    return index < gains.size() ? gains[index] : 0;
}

int CapCurve::gainBetween(std::size_t from, std::size_t to) const noexcept {
    const std::size_t first = std::min(indexOf(from), gains.size());
    const std::size_t last = std::clamp(indexOf(to), first, gains.size());
    return std::accumulate(gains.begin() + first, gains.begin() + last, 0);
}

std::size_t CapCurve::bandEndsAt(std::size_t statValue) const noexcept {
    const CapBand current = bandAt(statValue);
    for (std::size_t index = indexOf(statValue); index < bands.size(); ++index) {
        if (bands[index] != current) {
            return FirstStatValue + index;
        }
    }
    return limit;
}

} // namespace nioh::statcaps::caps
