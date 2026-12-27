#include "HostIdentity.h"

#include <windows.h>

#include <bcrypt.h>

#include <fstream>
#include <system_error>

namespace nioh::statcaps::native {

namespace {

bool computeSha256(std::vector<std::uint8_t>& data, std::array<std::uint8_t, 32>& digest) noexcept {
    const NTSTATUS status = BCryptHash(BCRYPT_SHA256_ALG_HANDLE, nullptr, 0u, data.data(),
                                       static_cast<ULONG>(data.size()), digest.data(),
                                       static_cast<ULONG>(digest.size()));
    return BCRYPT_SUCCESS(status);
}

} // namespace

const std::vector<Signature>& levelUpSignatures() {
    static const std::vector<Signature> signatures{
        {"Menu::LevelUp constructor", 0xBD44A0u,
         {0x40u, 0x53u, 0x48u, 0x83u, 0xECu, 0x20u, 0x48u, 0x8Bu, 0xD9u, 0xE8u, 0xF2u, 0xEBu, 0x01u, 0x00u, 0x48u, 0x8Du}},
        {"Menu::LevelUp stat preview", 0xBD7700u,
         {0x40u, 0x55u, 0x56u, 0x48u, 0x8Du, 0xACu, 0x24u, 0xA8u, 0xFDu, 0xFFu, 0xFFu, 0x48u, 0x81u, 0xECu, 0x58u, 0x03u}},
        {"stat limit getter", 0x8ED7F0u,
         {0x80u, 0xB9u, 0x44u, 0x92u, 0x16u, 0x00u, 0x00u, 0x74u, 0x0Fu, 0x80u, 0xB9u, 0x5Au, 0x92u, 0x16u, 0x00u, 0x00u}},
        {"skill point calculation", 0x906A20u,
         {0x40u, 0x57u, 0x41u, 0x54u, 0x41u, 0x55u, 0x41u, 0x56u, 0x41u, 0x57u, 0x48u, 0x83u, 0xECu, 0x30u, 0x48u, 0xC7u}},
        {"parameter calculation", 0x7B8FA0u,
         {0x48u, 0x8Bu, 0xC4u, 0x55u, 0x56u, 0x57u, 0x41u, 0x54u, 0x41u, 0x55u, 0x41u, 0x56u, 0x41u, 0x57u, 0x48u, 0x8Du}},
    };
    return signatures;
}

bool isSupportedExecutable(const std::filesystem::path& executable, std::string& reason) {
    const std::wstring name = executable.filename().wstring();
    if (CompareStringOrdinal(name.c_str(), -1, L"nioh.exe", -1, TRUE) != CSTR_EQUAL) {
        reason = "host is not nioh.exe";
        return false;
    }

    std::error_code error;
    if (std::filesystem::file_size(executable, error) != SupportedImageSize || error) {
        reason = "nioh.exe size does not match Steam 1.24.8.0";
        return false;
    }

    std::ifstream file(executable, std::ios::binary);
    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(SupportedImageSize));
    std::array<std::uint8_t, 32> digest{};
    if (!file.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size())) ||
        !computeSha256(bytes, digest)) {
        reason = "nioh.exe could not be hashed";
        return false;
    }
    if (digest != SupportedImageDigest) {
        reason = "nioh.exe SHA-256 does not match Steam 1.24.8.0";
        return false;
    }
    return true;
}

const char* findSignatureMismatch(const diagnostic::MemoryReader& memory, std::uintptr_t imageBase) noexcept {
    for (const Signature& signature : levelUpSignatures()) {
        std::array<std::uint8_t, 16> actual{};
        if (!memory.read(imageBase + signature.rva, actual.data(), actual.size()) || actual != signature.bytes) {
            return signature.name;
        }
    }
    return nullptr;
}

std::filesystem::path modulePath(void* module) {
    std::wstring path(32768u, L'\0');
    const DWORD length = GetModuleFileNameW(static_cast<HMODULE>(module), path.data(), static_cast<DWORD>(path.size()));
    path.resize(length < path.size() ? length : 0u);
    return path;
}

bool waitForSupportedGame(const diagnostic::MemoryReader& memory, std::uintptr_t imageBase, std::string& reason) {
    constexpr DWORD retryMs = 500u;
    constexpr int attempts = 240;
    if (!isSupportedExecutable(modulePath(nullptr), reason)) {
        return false;
    }
    const char* mismatch = nullptr;
    for (int attempt = 0; attempt < attempts; ++attempt) {
        mismatch = findSignatureMismatch(memory, imageBase);
        if (mismatch == nullptr) {
            return true;
        }
        Sleep(retryMs);
    }
    reason = std::string("code does not match: ") + mismatch;
    return false;
}

} // namespace nioh::statcaps::native
