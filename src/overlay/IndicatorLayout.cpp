#include "overlay/IndicatorLayout.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace nioh::statcaps::overlay {

namespace {

constexpr float ReferenceWidth = 1920.0f;
constexpr float ReferenceHeight = 1080.0f;
constexpr float IconSize = 16.0f;
constexpr float FirstIconLeft = 814.0f;
constexpr float IconSpacing = 18.0f;

// The rows of the game's menu are not evenly spaced.
constexpr std::array<float, 8> RowCenters{173.0f, 228.0f, 283.0f, 338.0f, 391.0f, 448.0f, 503.0f, 558.0f};

} // namespace

IndicatorLayout::IndicatorLayout(std::uint32_t viewportWidth, std::uint32_t viewportHeight) noexcept {
    const float width = static_cast<float>(viewportWidth);
    const float height = static_cast<float>(viewportHeight);
    scale = std::min(width / ReferenceWidth, height / ReferenceHeight);
    originX = (width - ReferenceWidth * scale) / 2.0f;
    originY = (height - ReferenceHeight * scale) / 2.0f;
}

std::uint32_t IndicatorLayout::iconSize() const noexcept {
    return static_cast<std::uint32_t>(std::clamp(std::lround(IconSize * scale), 8L, 256L));
}

PixelPosition IndicatorLayout::iconPosition(std::size_t statIndex, std::size_t effectIndex) const noexcept {
    const float centerY = RowCenters[std::min(statIndex, RowCenters.size() - 1u)];
    const float left = FirstIconLeft + IconSpacing * static_cast<float>(effectIndex);
    return {static_cast<int>(std::lround(originX + left * scale)),
            static_cast<int>(std::lround(originY + (centerY - IconSize / 2.0f) * scale))};
}

} // namespace nioh::statcaps::overlay
