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

constexpr std::uint32_t packColor(std::uint32_t red, std::uint32_t green, std::uint32_t blue) noexcept {
    return red | (green << 8u) | (blue << 16u) | 0xFF000000u;
}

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

std::uint32_t bandTint(caps::CapBand band) noexcept {
    switch (band) {
    case caps::CapBand::Full:
        return packColor(112u, 205u, 96u);
    case caps::CapBand::Reduced:
        return packColor(240u, 205u, 70u);
    case caps::CapBand::Minimal:
        return packColor(242u, 140u, 48u);
    case caps::CapBand::Capped:
        return packColor(226u, 72u, 66u);
    }
    return packColor(255u, 255u, 255u);
}

} // namespace nioh::statcaps::overlay
