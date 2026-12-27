#include "ProcessTextColorWriter.h"

#include <windows.h>

namespace nioh::statcaps::native {

bool ProcessTextColorWriter::write(std::uintptr_t address, const diagnostic::TextColor& color) const noexcept {
    SIZE_T written = 0u;
    return WriteProcessMemory(GetCurrentProcess(), reinterpret_cast<LPVOID>(address), color.data(), sizeof(color),
                              &written) != FALSE &&
           written == sizeof(color);
}

} // namespace nioh::statcaps::native
