#pragma once

#include "caps/CapCurve.h"
#include "caps/EffectCatalog.h"
#include "overlay/IndicatorLayout.h"

#include <array>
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
    bool isEnabled = true;
    bool hasIcons = true;
    bool hasIconColors = true;
    bool hasSharedValues = true; // What each raised stat adds to an effect they share
    bool hasSpreadColumns = true; // Moves the stat columns to make room for the icons
    std::array<bool, caps::EffectCount> hiddenEffects{};
    IconPlacement placement;

    ColorMode colorMode = ColorMode::WhenRaised;
    std::uint32_t idleTint = packColor(222u, 220u, 214u);
    std::uint32_t fullTint = packColor(96u, 178u, 108u);
    std::uint32_t reducedTint = packColor(200u, 176u, 96u);
    std::uint32_t minimalTint = packColor(204u, 134u, 72u);
    std::uint32_t cappedTint = packColor(200u, 96u, 94u);

    // The panel's numbers are thin text, so they use the game's colours unmuted.
    bool hasNumberColors = true;
    bool marksCappedValue = true; // The current value, when it does not grow
    std::uint32_t numberFullTint = packColor(75u, 240u, 102u);
    std::uint32_t numberReducedTint = packColor(255u, 224u, 100u);
    std::uint32_t numberMinimalTint = packColor(255u, 152u, 51u);
    std::uint32_t numberCappedTint = packColor(255u, 100u, 100u);

    bool isShown(caps::Effect effect) const noexcept { return !hiddenEffects[static_cast<std::size_t>(effect)]; }
    std::uint32_t tintFor(caps::CapBand band, bool isRaised) const noexcept;
    std::uint32_t numberTintFor(caps::CapBand band) const noexcept;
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
