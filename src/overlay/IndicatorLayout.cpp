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
// With the columns spread.
constexpr float SpreadIconSize = 20.0f;
constexpr float SpreadFirstIconLeft = 773.0f;
constexpr float SpreadIconSpacing = 32.0f;
constexpr float ValueSize = 16.0f;
// Confirmation box, measured on the same screen.
constexpr float ConfirmLeft = 652.0f;
constexpr float ConfirmTop = 377.0f;
constexpr float ConfirmRight = 1273.0f;
constexpr float ConfirmBottom = 678.0f;

// The rows of the game's menu are not evenly spaced.
constexpr std::array<float, 8> RowCenters{173.0f, 228.0f, 283.0f, 338.0f, 391.0f, 448.0f, 503.0f, 558.0f};

bool touchesConfirm(float left, float top, float right, float bottom) noexcept {
    return left < ConfirmRight && right > ConfirmLeft && top < ConfirmBottom && bottom > ConfirmTop;
}

} // namespace

IndicatorLayout::IndicatorLayout(std::uint32_t viewportWidth,
                                 std::uint32_t viewportHeight,
                                 const IconPlacement& iconPlacement,
                                 bool areColumnsSpread) noexcept
    : placement(iconPlacement), isSpread(areColumnsSpread) {
    const float zoom = static_cast<float>(iconPlacement.sizePercent) / 100.0f;
    referenceSize = (isSpread ? SpreadIconSize : IconSize) * zoom;
    referenceValueSize = ValueSize * std::clamp(zoom, 0.75f, 1.0f);
    firstIconLeft = isSpread ? SpreadFirstIconLeft : FirstIconLeft;
    // Spread icons only move further apart when they would touch each other.
    const float tightSpacing = IconSpacing * referenceSize / IconSize;
    iconSpacing = isSpread ? std::max(SpreadIconSpacing, tightSpacing) : tightSpacing;
    const float width = static_cast<float>(viewportWidth);
    const float height = static_cast<float>(viewportHeight);
    scale = std::min(width / ReferenceWidth, height / ReferenceHeight);
    originX = (width - ReferenceWidth * scale) / 2.0f;
    originY = (height - ReferenceHeight * scale) / 2.0f;
}

std::uint32_t IndicatorLayout::iconSize() const noexcept {
    return sizeInPixels(referenceSize);
}

std::uint32_t IndicatorLayout::valueSize() const noexcept {
    return sizeInPixels(referenceValueSize);
}

std::uint32_t IndicatorLayout::sizeInPixels(float size) const noexcept {
    return static_cast<std::uint32_t>(std::clamp(std::lround(size * scale), 8L, 256L));
}

PixelPosition IndicatorLayout::toPixels(ReferencePoint point) const noexcept {
    return {static_cast<int>(std::lround(originX + point.x * scale)),
            static_cast<int>(std::lround(originY + point.y * scale))};
}

std::size_t IndicatorLayout::slotOf(std::size_t iconIndex, std::size_t iconsInRow) const noexcept {
    return !isSpread && iconsInRow == 2u ? iconIndex * 2u : iconIndex;
}

PixelPosition IndicatorLayout::iconPosition(std::size_t statIndex, std::size_t slot) const noexcept {
    return toPixels(referencePosition(statIndex, slot));
}

PixelPosition IndicatorLayout::valuePosition(std::size_t statIndex, std::size_t slot) const noexcept {
    return toPixels(referenceValuePosition(statIndex, slot));
}

bool IndicatorLayout::isBehindConfirm(std::size_t statIndex, std::size_t slot) const noexcept {
    const ReferencePoint corner = referencePosition(statIndex, slot);
    return touchesConfirm(corner.x, corner.y, corner.x + referenceSize, corner.y + referenceSize);
}

// A value may be up to twice as wide as its square.
bool IndicatorLayout::isValueBehindConfirm(std::size_t statIndex, std::size_t slot) const noexcept {
    const ReferencePoint corner = referenceValuePosition(statIndex, slot);
    return touchesConfirm(corner.x - referenceValueSize / 2.0f, corner.y, corner.x + referenceValueSize * 1.5f,
                          corner.y + referenceValueSize);
}

IndicatorLayout::ReferencePoint IndicatorLayout::referenceValuePosition(std::size_t statIndex,
                                                                        std::size_t slot) const noexcept {
    const ReferencePoint icon = referencePosition(statIndex, slot);
    return {icon.x + (referenceSize - referenceValueSize) / 2.0f, icon.y + referenceSize};
}

// Larger icons keep the left edge and the centre of the row, and spread out.
IndicatorLayout::ReferencePoint IndicatorLayout::referencePosition(std::size_t statIndex,
                                                                   std::size_t slot) const noexcept {
    const float centerY = RowCenters[std::min(statIndex, RowCenters.size() - 1u)];
    return {firstIconLeft + iconSpacing * static_cast<float>(slot) + static_cast<float>(placement.offsetX),
            centerY - referenceSize / 2.0f + static_cast<float>(placement.offsetY)};
}

} // namespace nioh::statcaps::overlay
