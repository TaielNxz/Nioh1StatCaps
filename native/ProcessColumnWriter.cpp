#include "ProcessColumnWriter.h"

#include "game/PanelLayout.h"

#include <windows.h>

namespace nioh::statcaps::native {

namespace {

// The game changes other bits of the same field, so this must be atomic:
// WriteProcessMemory could undo one of its changes.
bool setBits(std::uintptr_t address, std::uint32_t bits) noexcept {
    __try {
        InterlockedOr(reinterpret_cast<volatile LONG*>(address), static_cast<LONG>(bits));
        return true;
    } __except (GetExceptionCode() == EXCEPTION_ACCESS_VIOLATION ? EXCEPTION_EXECUTE_HANDLER
                                                                 : EXCEPTION_CONTINUE_SEARCH) {
        return false;
    }
}

} // namespace

bool ProcessColumnWriter::move(std::uintptr_t positionAddress, std::uintptr_t flagsAddress, float x) const noexcept {
    SIZE_T written = 0u;
    return WriteProcessMemory(GetCurrentProcess(), reinterpret_cast<LPVOID>(positionAddress), &x, sizeof(x),
                              &written) != FALSE &&
           written == sizeof(x) && requestUpdate(flagsAddress);
}

bool ProcessColumnWriter::requestUpdate(std::uintptr_t flagsAddress) const noexcept {
    return setBits(flagsAddress, game::PaneMovedFlag);
}

} // namespace nioh::statcaps::native
