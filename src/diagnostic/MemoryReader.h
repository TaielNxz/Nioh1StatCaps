#pragma once

#include <cstddef>
#include <cstdint>

namespace nioh::statcaps::diagnostic {

// Read-only access to the game's memory. There is no write counterpart on purpose.
class MemoryReader {
public:
    virtual ~MemoryReader() = default;

    // Returns false, without throwing, unless every byte could be read.
    virtual bool read(std::uintptr_t address, void* destination, std::size_t size) const noexcept = 0;
};

} // namespace nioh::statcaps::diagnostic
