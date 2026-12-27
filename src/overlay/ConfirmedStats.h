#pragma once

#include "game/LevelUpLayout.h"

#include <array>
#include <cstdint>

namespace nioh::statcaps::overlay {

// Stats the character already has, as opposed to those being raised. The game
// writes the pending stats over them for an instant to build its preview, so a
// change only counts once it has lasted several frames.
class ConfirmedStats {
public:
    using Stats = std::array<std::int32_t, game::StatCount>;

    void update(const Stats& read) noexcept;

    // For when the menu is not on screen. The next read is accepted at once.
    void reset() noexcept;

    const Stats& values() const noexcept { return accepted; }

private:
    Stats accepted{};
    Stats candidate{};
    int candidateFrames = 0;
    bool hasValues = false;
};

} // namespace nioh::statcaps::overlay
