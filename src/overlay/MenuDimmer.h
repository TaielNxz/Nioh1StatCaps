#pragma once

#include <chrono>
#include <cstdint>

namespace nioh::statcaps::overlay {

// Darkens the icons together with the menu while a window covers it. The
// final brightness was measured on screenshots. The duration is an approximation:
// the game's own animation has not been measured.
class MenuDimmer {
public:
    using TimePoint = std::chrono::steady_clock::time_point;

    void update(bool isCovered, TimePoint now) noexcept;

    // Back to full brightness at once, for when the menu is not on screen.
    void reset() noexcept;

    // Scales red, green and blue. Alpha stays, as under a black layer.
    std::uint32_t apply(std::uint32_t tint) const noexcept;

private:
    float progress = 0.0f; // 0 = normal, 1 = fully dimmed
    TimePoint lastUpdate{};
};

} // namespace nioh::statcaps::overlay
