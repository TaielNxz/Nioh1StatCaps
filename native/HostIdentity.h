#pragma once

#include "diagnostic/MemoryReader.h"

#include <array>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace nioh::statcaps::native {

struct Signature {
    const char* name;
    std::uintptr_t rva;
    std::array<std::uint8_t, 16> bytes;
};

// Steam 1.24.8.0 nioh.exe, the same identity checked by Nioh1UiFramework.
constexpr std::uintmax_t SupportedImageSize = 26943456u;
constexpr std::array<std::uint8_t, 32> SupportedImageDigest{
    0x0Cu, 0x35u, 0x08u, 0xC6u, 0xB4u, 0xD0u, 0x69u, 0x6Du, 0x84u, 0x42u, 0x39u, 0x49u, 0xDFu, 0x9Fu, 0xACu, 0xCBu,
    0x3Fu, 0x9Cu, 0x6Du, 0x93u, 0x83u, 0x38u, 0x54u, 0xE1u, 0xE1u, 0x7Au, 0x78u, 0xD6u, 0x6Du, 0xEFu, 0xC3u, 0x89u};

// Functions that justify the offsets in LevelUpLayout.h.
const std::vector<Signature>& levelUpSignatures();

// Checks file name, size and SHA-256. On failure, reason explains which one.
bool isSupportedExecutable(const std::filesystem::path& executable, std::string& reason);

// The game's code is encrypted on disk, so this only matches once it has been
// unpacked in memory. Returns the name of the first mismatch, or nullptr.
const char* findSignatureMismatch(const diagnostic::MemoryReader& memory, std::uintptr_t imageBase) noexcept;

// Path of a loaded module, or an empty path. A null module is the executable.
std::filesystem::path modulePath(void* module);

// Blocks until the game's code is unpacked and matches, up to two minutes. Call
// it from a worker thread only. On failure, reason explains why.
bool waitForSupportedGame(const diagnostic::MemoryReader& memory, std::uintptr_t imageBase, std::string& reason);

} // namespace nioh::statcaps::native
