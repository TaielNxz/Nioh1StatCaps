#include "HostIdentity.h"
#include "Nioh1UiFrameworkApi.h"
#include "ProcessColumnWriter.h"
#include "ProcessMemoryReader.h"
#include "ProcessTextColorWriter.h"
#include "overlay/IconSettings.h"
#include "overlay/IndicatorOverlay.h"

#include <windows.h>

#include <cstdio>
#include <exception>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <string>

namespace {

using namespace nioh::statcaps;

constexpr DWORD FrameworkRetryMs = 250u;
constexpr int FrameworkAttempts = 240;

class LogFile {
public:
    explicit LogFile(const std::filesystem::path& path) : file(path, std::ios::trunc) {}

    void write(const std::string& message) {
        SYSTEMTIME now{};
        GetLocalTime(&now);
        char time[16]{};
        std::snprintf(time, sizeof(time), "%02u:%02u:%02u ", now.wHour, now.wMinute, now.wSecond);
        const std::lock_guard<std::mutex> lock(mutex);
        file << time << message << std::endl;
    }

private:
    std::mutex mutex;
    std::ofstream file;
};

const NiohUiFrameworkApiV1* waitForFramework() {
    for (int attempt = 0; attempt < FrameworkAttempts; ++attempt) {
        if (const HMODULE framework = GetModuleHandleW(L"Nioh1UiFramework.dll")) {
            const auto getApi =
                reinterpret_cast<Nioh1UiFrameworkGetApiFn>(GetProcAddress(framework, "Nioh1UiFramework_GetApi"));
            const NiohUiFrameworkApiV1* api = getApi != nullptr ? getApi(NIOH_UI_FRAMEWORK_API_VERSION_1) : nullptr;
            const bool isCompatible = api != nullptr && api->api_version == NIOH_UI_FRAMEWORK_API_VERSION_1 &&
                                      api->struct_size >= sizeof(NiohUiFrameworkApiV1);
            return isCompatible ? api : nullptr;
        }
        Sleep(FrameworkRetryMs);
    }
    return nullptr;
}

// Read each time the menu opens, so only a different result reaches the log.
overlay::IconSettings loadSettings(const std::filesystem::path& file, LogFile& log, std::string& lastReport) {
    const overlay::LoadedSettings loaded = overlay::loadIconSettings(file);
    if (loaded.report != lastReport) {
        lastReport = loaded.report;
        log.write(loaded.report);
    }
    return loaded.settings;
}

void startOverlay(LogFile& log, const std::filesystem::path& settingsFile) {
    static const native::ProcessMemoryReader memory;
    static const native::ProcessTextColorWriter colorWriter;
    static const native::ProcessColumnWriter columnWriter;
    const auto imageBase = reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr));
    log.write("Nioh1StatCaps started (only writes the colour of the level-up panel's numbers and the position of its new values and increases)");

    std::string reason;
    if (!native::waitForSupportedGame(memory, imageBase, reason)) {
        log.write("INACTIVE: " + reason);
        return;
    }
    const NiohUiFrameworkApiV1* api = waitForFramework();
    if (api == nullptr) {
        log.write("INACTIVE: Nioh1UiFramework.dll with API 1 was not found");
        return;
    }

    // Never destroyed: the framework may call it until the process ends.
    auto* overlay = new overlay::IndicatorOverlay(
        *api, memory, colorWriter, columnWriter, imageBase, [&log](const std::string& message) { log.write(message); },
        [&log, settingsFile, lastReport = std::string()]() mutable {
            return loadSettings(settingsFile, log, lastReport);
        });
    if (!overlay->registerSurface()) {
        delete overlay;
        log.write("INACTIVE: the framework rejected the surface");
        return;
    }
    log.write("ACTIVE: surface registered");
}

DWORD WINAPI runOverlay(LPVOID module) noexcept {
    try {
        const std::filesystem::path directory = native::modulePath(module).parent_path();
        auto* log = new LogFile(directory / L"Nioh1StatCaps.log");
        try {
            startOverlay(*log, directory / L"Nioh1StatCaps.ini");
        } catch (const std::exception& error) {
            log->write(std::string("STOPPED: ") + error.what());
        }
    } catch (...) {
        // Nothing may escape into the game's process.
    }
    return 0u;
}

} // namespace

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(instance);
        // The framework keeps calling into this module, so it must never be unloaded.
        HMODULE pinned = nullptr;
        if (GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN,
                               reinterpret_cast<LPCWSTR>(&runOverlay), &pinned) == FALSE) {
            return TRUE;
        }
        const HANDLE thread = CreateThread(nullptr, 0u, runOverlay, instance, 0u, nullptr);
        if (thread != nullptr) {
            CloseHandle(thread);
        }
    }
    return TRUE;
}
