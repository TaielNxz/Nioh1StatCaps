#pragma once

#include "caps/CapCurve.h"

#include <cstdint>
#include <filesystem>
#include <istream>
#include <string>

namespace nioh::statcaps::overlay {

enum class ColorMode { WhenRaised, Always };

// Tint in the framework's order: red in the lowest byte, alpha in the highest.
constexpr std::uint32_t packColor(std::uint32_t red, std::uint32_t green, std::uint32_t blue) noexcept {
    return red | (green << 8u) | (blue << 16u) | 0xFF000000u;
}

// The band colours have the hues of the game's own text colours, but muted: a
// filled icon stands out more than thin text of the same colour. The idle one is
// slightly darker than the menu's text for the same reason.
struct IconSettings {
    ColorMode colorMode = ColorMode::WhenRaised;
    std::uint32_t idleTint = packColor(222u, 220u, 214u);
    std::uint32_t fullTint = packColor(96u, 178u, 108u);
    std::uint32_t reducedTint = packColor(200u, 176u, 96u);
    std::uint32_t minimalTint = packColor(204u, 134u, 72u);
    std::uint32_t cappedTint = packColor(200u, 96u, 94u);

    std::uint32_t tintFor(caps::CapBand band, bool isRaised) const noexcept;
};

struct LoadedSettings {
    IconSettings settings;
    std::string report; // One line for the log
};

// "Key = value" lines. Those starting with ';' or '#' are comments. Anything
// missing or invalid keeps its default, and the report names the first problem.
LoadedSettings parseIconSettings(std::istream& input);

// A missing file is not an error: every value keeps its default.
LoadedSettings loadIconSettings(const std::filesystem::path& file);

} // namespace nioh::statcaps::overlay
