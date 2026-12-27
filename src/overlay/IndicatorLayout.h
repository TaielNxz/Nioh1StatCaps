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
// on a 1920 x 1080 screenshot. If the mod has spread the columns, there is room for
// larger icons further apart. Other 16:9 sizes scale with it. For any other
// aspect ratio the menu is assumed to stay centred, which is not verified.
class IndicatorLayout {
public:
    IndicatorLayout(std::uint32_t viewportWidth,
                    std::uint32_t viewportHeight,
                    const IconPlacement& iconPlacement = {},
                    bool areColumnsSpread = false) noexcept;

    std::uint32_t iconSize() const noexcept;

    // Side of the square that holds a value. It follows the icons only from 75 % to
    // 100 %: smaller digits are not legible and larger ones reach the next row.
    std::uint32_t valueSize() const noexcept;

    // Each row has three slots. With the game's columns, two icons use the outer
    // ones, so that there is room for a value under each.
    std::size_t slotOf(std::size_t iconIndex, std::size_t iconsInRow) const noexcept;

    // Top-left corner of the icon, without its outline and shadow.
    PixelPosition iconPosition(std::size_t statIndex, std::size_t slot) const noexcept;

    // Top-left corner of the value's square, centred right under the icon.
    PixelPosition valuePosition(std::size_t statIndex, std::size_t slot) const noexcept;

    // True if the confirmation box covers any part of the icon, or of its value.
    bool isBehindConfirm(std::size_t statIndex, std::size_t slot) const noexcept;
    bool isValueBehindConfirm(std::size_t statIndex, std::size_t slot) const noexcept;

private:
    struct ReferencePoint {
        float x = 0.0f;
        float y = 0.0f;
    };

    // Top-left corner on a 1920 x 1080 screen.
    ReferencePoint referencePosition(std::size_t statIndex, std::size_t slot) const noexcept;

    ReferencePoint referenceValuePosition(std::size_t statIndex, std::size_t slot) const noexcept;
    PixelPosition toPixels(ReferencePoint point) const noexcept;
    std::uint32_t sizeInPixels(float size) const noexcept;

    IconPlacement placement;
    bool isSpread = false;
    float firstIconLeft = 0.0f;
    float iconSpacing = 0.0f;
    float referenceSize = 0.0f;
    float referenceValueSize = 0.0f;
    float scale = 0.0f;
    float originX = 0.0f;
    float originY = 0.0f;
};

} // namespace nioh::statcaps::overlay
