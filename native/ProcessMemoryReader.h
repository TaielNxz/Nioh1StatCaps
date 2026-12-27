#pragma once

#include "diagnostic/MemoryReader.h"

namespace nioh::statcaps::native {

// Reads this process through ReadProcessMemory, which reports an error instead
// of crashing if the game releases a page between a check and the copy.
class ProcessMemoryReader final : public diagnostic::MemoryReader {
public:
    bool read(std::uintptr_t address, void* destination, std::size_t size) const noexcept override;
};

} // namespace nioh::statcaps::native
