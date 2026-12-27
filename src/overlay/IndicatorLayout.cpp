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
// Confirmation box, measured on the same screen.
constexpr float ConfirmLeft = 652.0f;
constexpr float ConfirmTop = 377.0f;
constexpr float ConfirmRight = 1273.0f;
constexpr float ConfirmBottom = 678.0f;

// The rows of the game's menu are not evenly spaced.
constexpr std::array<float, 8> RowCenters{173.0f, 228.0f, 283.0f, 338.0f, 391.0f, 448.0f, 503.0f, 558.0f};

} // namespace

IndicatorLayout::IndicatorLayout(std::uint32_t viewportWidth, std::uint32_t viewportHeight, const IconPlacement& iconPlacement) noexcept
    : placement(iconPlacement), referenceSize(IconSize * static_cast<float>(iconPlacement.sizePercent) / 100.0f) {
    const float width = static_cast<float>(viewportWidth);
    const float height = static_cast<float>(viewportHeight);
    scale = std::min(width / ReferenceWidth, height / ReferenceHeight);
    originX = (width - ReferenceWidth * scale) / 2.0f;
    originY = (height - ReferenceHeight * scale) / 2.0f;
}

std::uint32_t IndicatorLayout::iconSize() const noexcept {
    return static_cast<std::uint32_t>(std::clamp(std::lround(referenceSize * scale), 8L, 256L));
}

PixelPosition IndicatorLayout::iconPosition(std::size_t statIndex, std::size_t effectIndex) const noexcept {
    const ReferencePoint corner = referencePosition(statIndex, effectIndex);
    return {static_cast<int>(std::lround(originX + corner.x * scale)),
            static_cast<int>(std::lround(originY + corner.y * scale))};
}

bool IndicatorLayout::isBehindConfirm(std::size_t statIndex, std::size_t effectIndex) const noexcept {
    const ReferencePoint corner = referencePosition(statIndex, effectIndex);
    return corner.x < ConfirmRight && corner.x + referenceSize > ConfirmLeft && corner.y < ConfirmBottom &&
           corner.y + referenceSize > ConfirmTop;
}

// Larger icons keep the left edge and the centre of the row, and spread out.
IndicatorLayout::ReferencePoint IndicatorLayout::referencePosition(std::size_t statIndex,
                                                                   std::size_t effectIndex) const noexcept {
    const float centerY = RowCenters[std::min(statIndex, RowCenters.size() - 1u)];
    const float spacing = IconSpacing * referenceSize / IconSize;
    return {FirstIconLeft + spacing * static_cast<float>(effectIndex) + static_cast<float>(placement.offsetX),
            centerY - referenceSize / 2.0f + static_cast<float>(placement.offsetY)};
}

} // namespace nioh::statcaps::overlay
