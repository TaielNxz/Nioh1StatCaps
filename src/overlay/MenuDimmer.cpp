#include "overlay/MenuDimmer.h"

#include <algorithm>

namespace nioh::statcaps::overlay {

namespace {

constexpr float DimmedBrightness = 0.44f;
constexpr std::chrono::duration<float> TransitionTime{0.15f};

} // namespace

void MenuDimmer::update(bool isCovered, TimePoint now) noexcept {
    const std::chrono::duration<float> elapsed = now - lastUpdate;
    lastUpdate = now;
    const float step = elapsed / TransitionTime;
    progress = std::clamp(progress + (isCovered ? step : -step), 0.0f, 1.0f);
}

void MenuDimmer::reset() noexcept {
    progress = 0.0f;
}

std::uint32_t MenuDimmer::apply(std::uint32_t tint) const noexcept {
    const float brightness = 1.0f - progress * (1.0f - DimmedBrightness);
    std::uint32_t result = tint & 0xFF000000u;
    for (std::uint32_t shift = 0u; shift < 24u; shift += 8u) {
        const float channel = static_cast<float>((tint >> shift) & 0xFFu);
        result |= static_cast<std::uint32_t>(channel * brightness + 0.5f) << shift;
    }
    return result;
}

} // namespace nioh::statcaps::overlay
