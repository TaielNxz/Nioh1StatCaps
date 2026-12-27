#pragma once

#include "caps/CapCurve.h"

#include <cstddef>
#include <cstdint>

namespace nioh::statcaps::overlay {

struct PixelPosition {
    int x = 0;
    int y = 0;
};

// Places the icons to the right of the "+1" column of the level-up menu. Measured
// on a 1920 x 1080 screenshot. Other 16:9 sizes scale with it. For any other
// aspect ratio the menu is assumed to stay centred, which is not verified.
class IndicatorLayout {
public:
    IndicatorLayout(std::uint32_t viewportWidth, std::uint32_t viewportHeight) noexcept;

    std::uint32_t iconSize() const noexcept;

    // Top-left corner of the icon, without its outline and shadow.
    PixelPosition iconPosition(std::size_t statIndex, std::size_t effectIndex) const noexcept;

private:
    float scale = 0.0f;
    float originX = 0.0f;
    float originY = 0.0f;
};

// Tint in the framework's order: red in the lowest byte, alpha in the highest.
std::uint32_t bandTint(caps::CapBand band) noexcept;

} // namespace nioh::statcaps::overlay
