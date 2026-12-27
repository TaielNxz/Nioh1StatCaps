#include "ProcessMemoryReader.h"

#include <windows.h>

namespace nioh::statcaps::native {

bool ProcessMemoryReader::read(std::uintptr_t address, void* destination, std::size_t size) const noexcept {
    SIZE_T copied = 0u;
    return ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<LPCVOID>(address), destination, size, &copied) !=
               FALSE &&
           copied == size;
}

} // namespace nioh::statcaps::native
