#pragma once

#include <cstddef>
#include <cstdint>

namespace nioh::statcaps::overlay {

struct PixelPosition {
    int x = 0;
    int y = 0;
};

// Changes chosen by the player. The offsets are pixels of a 1920 x 1080 screen, so
// they mean the same at any resolution.
struct IconPlacement {
    int sizePercent = 100;
    int offsetX = 0; // To the right
    int offsetY = 0; // Down

    bool operator==(const IconPlacement& other) const noexcept {
        return sizePercent == other.sizePercent && offsetX == other.offsetX && offsetY == other.offsetY;
    }
};

// Places the icons to the right of the "+1" column of the level-up menu. Measured
// on a 1920 x 1080 screenshot. Other 16:9 sizes scale with it. For any other
// aspect ratio the menu is assumed to stay centred, which is not verified.
class IndicatorLayout {
public:
    IndicatorLayout(std::uint32_t viewportWidth, std::uint32_t viewportHeight, const IconPlacement& iconPlacement = {}) noexcept;

    std::uint32_t iconSize() const noexcept;

    // Top-left corner of the icon, without its outline and shadow.
    PixelPosition iconPosition(std::size_t statIndex, std::size_t effectIndex) const noexcept;

    // True if the confirmation box covers any part of the icon.
    bool isBehindConfirm(std::size_t statIndex, std::size_t effectIndex) const noexcept;

private:
    struct ReferencePoint {
        float x = 0.0f;
        float y = 0.0f;
    };

    // Top-left corner on a 1920 x 1080 screen.
    ReferencePoint referencePosition(std::size_t statIndex, std::size_t effectIndex) const noexcept;

    IconPlacement placement;
    float referenceSize = 0.0f;
    float scale = 0.0f;
    float originX = 0.0f;
    float originY = 0.0f;
};

} // namespace nioh::statcaps::overlay
