#pragma once

#include "overlay/ColumnSpacer.h"

namespace nioh::statcaps::native {

// Reports an error instead of crashing if the game has released the page.
class ProcessColumnWriter final : public overlay::ColumnWriter {
public:
    bool move(std::uintptr_t positionAddress, std::uintptr_t flagsAddress, float x) const noexcept override;
    bool requestUpdate(std::uintptr_t flagsAddress) const noexcept override;
};

} // namespace nioh::statcaps::native
