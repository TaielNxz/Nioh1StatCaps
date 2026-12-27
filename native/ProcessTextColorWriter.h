#pragma once

#include "overlay/NumberColors.h"

namespace nioh::statcaps::native {

// Writes through WriteProcessMemory, which reports an error instead of crashing
// if the game has released the page.
class ProcessTextColorWriter final : public overlay::TextColorWriter {
public:
    bool write(std::uintptr_t address, const diagnostic::TextColor& color) const noexcept override;
};

} // namespace nioh::statcaps::native
