#pragma once

#include "caps/EffectCatalog.h"

#include <cstdint>
#include <vector>

namespace nioh::statcaps::overlay {

struct IconImage {
    std::uint32_t width = 0u;
    std::uint32_t height = 0u;
    // Distance from the image's edge to the icon, taken by outline and shadow.
    std::uint32_t padding = 0u;
    // Tightly packed, straight alpha. The icon is white so that a tint gives it
    // its colour, while its dark outline and shadow stay dark.
    std::vector<std::uint8_t> rgba;
};

// iconSize is the side of the icon in pixels, without its outline and shadow.
IconImage rasterizeEffect(caps::Effect effect, std::uint32_t iconSize);

} // namespace nioh::statcaps::overlay
