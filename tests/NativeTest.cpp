#include "HostIdentity.h"
#include "ProcessColumnWriter.h"
#include "ProcessMemoryReader.h"
#include "ProcessTextColorWriter.h"
#include "TestSupport.h"

#include <windows.h>

#include <array>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <thread>

namespace {

using namespace nioh::statcaps;
using test::FakeMemory;
using test::require;

std::filesystem::path diagnosticDll;
std::filesystem::path overlayDll;

void readsOnlyAccessiblePages() {
    const native::ProcessMemoryReader memory;
    SYSTEM_INFO info{};
    GetSystemInfo(&info);
    auto* pages = static_cast<std::uint8_t*>(
        VirtualAlloc(nullptr, 2u * info.dwPageSize, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    require(pages != nullptr, "VirtualAlloc failed");
    DWORD previous = 0u;
    VirtualProtect(pages + info.dwPageSize, info.dwPageSize, PAGE_NOACCESS, &previous);
    const std::uintptr_t lastValue = reinterpret_cast<std::uintptr_t>(pages) + info.dwPageSize - 4u;
    pages[info.dwPageSize - 4u] = 42u;

    std::uint32_t value = 0u;
    std::uint64_t crossing = 0u;
    const bool readInside = memory.read(lastValue, &value, sizeof(value));
    const bool readAcross = memory.read(lastValue, &crossing, sizeof(crossing));
    const bool readNull = memory.read(0u, &value, sizeof(value));
    VirtualFree(pages, 0u, MEM_RELEASE);
    require(readInside && value == 42u, "A valid read failed");
    require(!readAcross && !readNull, "An invalid read must fail without crashing");
}

void writesOnlyAColor() {
    const native::ProcessTextColorWriter writer;
    std::array<std::uint32_t, 6> values{1u, 2u, 3u, 4u, 5u, 6u};
    require(writer.write(reinterpret_cast<std::uintptr_t>(&values[1]), {7u, 7u, 7u, 7u}), "A valid write failed");
    require(values == std::array<std::uint32_t, 6>{1u, 7u, 7u, 7u, 7u, 6u}, "Wrote outside the colour");
    void* const page = VirtualAlloc(nullptr, 4096u, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    require(page != nullptr && VirtualFree(page, 0u, MEM_RELEASE) != FALSE, "VirtualAlloc failed");
    require(!writer.write(reinterpret_cast<std::uintptr_t>(page), {}) && !writer.write(0u, {}),
            "A released page must fail without crashing");
}

void movesOnlyAColumn() {
    const native::ProcessColumnWriter writer;
    std::array<float, 3> position{1.0f, 2.0f, 3.0f};
    std::array<std::uint32_t, 3> flags{0u, 0x13980u, 0u};
    const auto positionAddress = reinterpret_cast<std::uintptr_t>(&position[1]);
    const auto flagsAddress = reinterpret_cast<std::uintptr_t>(&flags[1]);
    require(writer.move(positionAddress, flagsAddress, -42.0f), "A valid write failed");
    require(position == std::array<float, 3>{1.0f, -42.0f, 3.0f}, "Wrote outside the position");
    require(flags == std::array<std::uint32_t, 3>{0u, 0x13990u, 0u}, "Only one mark may change");
    void* const page = VirtualAlloc(nullptr, 4096u, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    require(page != nullptr && VirtualFree(page, 0u, MEM_RELEASE) != FALSE, "VirtualAlloc failed");
    const auto released = reinterpret_cast<std::uintptr_t>(page);
    require(!writer.move(released, flagsAddress, 1.0f) && !writer.requestUpdate(released) && !writer.requestUpdate(0u),
            "A released page must fail without crashing");
}

void detectsForeignCode() {
    constexpr std::uintptr_t ImageBase = 0x140000000u;
    FakeMemory memory;
    require(native::findSignatureMismatch(memory, ImageBase) != nullptr, "Unreadable code must be rejected");
    for (const native::Signature& signature : native::levelUpSignatures()) {
        memory.map(ImageBase + signature.rva, signature.bytes.size());
        memory.write(ImageBase + signature.rva, signature.bytes);
    }
    require(native::findSignatureMismatch(memory, ImageBase) == nullptr, "Matching code must be accepted");
    memory.write(ImageBase + 0x906A20u, std::uint8_t{0u});
    require(native::findSignatureMismatch(memory, ImageBase) != nullptr, "One different byte must be rejected");
}

void rejectsOtherExecutables() {
    std::string reason;
    require(!native::isSupportedExecutable(L"C:\\Games\\nioh2.exe", reason), "nioh2.exe must be rejected");
    const std::filesystem::path directory = diagnosticDll.parent_path() / L"fake-host";
    std::filesystem::create_directories(directory);
    const std::filesystem::path fake = directory / L"nioh.exe";
    std::ofstream(fake, std::ios::binary) << "not the game";
    require(!native::isSupportedExecutable(fake, reason) && reason.find("size") != std::string::npos,
            "Another size must be rejected");
    std::filesystem::resize_file(fake, native::SupportedImageSize);
    require(!native::isSupportedExecutable(fake, reason) && reason.find("SHA-256") != std::string::npos,
            "Another hash must be rejected");
    std::filesystem::remove_all(directory);
}

// Loads a real DLL here, a process that is not the game.
void requireInactive(const std::filesystem::path& dll, const wchar_t* logName) {
    const std::filesystem::path logPath = dll.parent_path() / logName;
    std::filesystem::remove(logPath);
    require(LoadLibraryW(dll.c_str()) != nullptr, "The DLL could not be loaded");

    std::string text;
    for (int attempt = 0; attempt < 100 && text.find("INACTIVE") == std::string::npos; ++attempt) {
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        std::ifstream log(logPath);
        text.assign(std::istreambuf_iterator<char>(log), {});
    }
    require(text.find("INACTIVE: host is not nioh.exe") != std::string::npos, "The DLL must declare itself inactive");
}

void staysInactiveOutsideTheGame() {
    const std::filesystem::path table = diagnosticDll.parent_path() / L"levelup-table.csv";
    const std::filesystem::path panes = diagnosticDll.parent_path() / L"levelup-panes.csv";
    std::filesystem::remove(table);
    std::filesystem::remove(panes);
    requireInactive(diagnosticDll, L"diagnostic.log");
    require(!std::filesystem::exists(table) && !std::filesystem::exists(panes), "Nothing may be captured outside the game");
    requireInactive(overlayDll, L"Nioh1StatCaps.log");
}

} // namespace

int main(int argc, char** argv) {
    if (argc != 3) {
        std::cerr << "Usage: NativeTest <diagnostic dll> <overlay dll>\n";
        return 2;
    }
    diagnosticDll = argv[1];
    overlayDll = argv[2];
    return test::runTests({{"reads only accessible pages", readsOnlyAccessiblePages},
                           {"writes only a color", writesOnlyAColor},
                           {"moves only a column", movesOnlyAColumn},
                           {"detects foreign code", detectsForeignCode},
                           {"rejects other executables", rejectsOtherExecutables},
                           {"stays inactive outside the game", staysInactiveOutsideTheGame}});
}
