#pragma once

#include <cstddef>
#include <cstdint>

namespace nioh::statcaps::diagnostic {

// Read-only access to the game's memory. What the mod writes, the
// colour of some texts and the position of four elements of the menu, has its own
// interfaces (overlay::TextColorWriter and overlay::ColumnWriter).
class MemoryReader {
public:
    virtual ~MemoryReader() = default;

    // Returns false, without throwing, unless every byte could be read.
    virtual bool read(std::uintptr_t address, void* destination, std::size_t size) const noexcept = 0;
};

template <typename Value>
bool readValue(const MemoryReader& memory, std::uintptr_t address, Value& value) noexcept {
    return memory.read(address, &value, sizeof(value));
}

// Fails on a null pointer too.
inline bool readPointer(const MemoryReader& memory, std::uintptr_t address, std::uintptr_t& pointer) noexcept {
    return readValue(memory, address, pointer) && pointer != 0u;
}

} // namespace nioh::statcaps::diagnostic
