#include "HostIdentity.h"
#include "ProcessMemoryReader.h"
#include "diagnostic/CaptureReport.h"
#include "diagnostic/LevelUpCapture.h"

#include <windows.h>

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace {

using namespace nioh::statcaps;

constexpr DWORD PollIntervalMs = 200u;
constexpr int MaxStatRows = 500;

class Diagnostic {
public:
    explicit Diagnostic(std::filesystem::path outputDirectory)
        : directory(std::move(outputDirectory)), log(directory / L"diagnostic.log", std::ios::trunc) {}

    void run() {
        writeLog("Nioh1StatCaps diagnostic started (read-only)");
        std::string reason;
        if (!native::waitForSupportedGame(memory, imageBase, reason)) {
            writeLog("INACTIVE: " + reason);
            return;
        }
        writeLog("ACTIVE: waiting for the level-up menu");
        while (!tableSaved || statRows < MaxStatRows) {
            poll();
            Sleep(PollIntervalMs);
        }
        writeLog("FINISHED: row limit reached");
    }

    void writeLog(const std::string& message) {
        SYSTEMTIME now{};
        GetLocalTime(&now);
        char time[16]{};
        std::snprintf(time, sizeof(time), "%02u:%02u:%02u ", now.wHour, now.wMinute, now.wSecond);
        log << time << message << std::endl;
    }

private:
    void poll() {
        diagnostic::StatSnapshot snapshot;
        const diagnostic::CaptureStatus status = diagnostic::captureStats(memory, imageBase, snapshot);
        // A momentary change is expected while the game builds its preview.
        if (status != diagnostic::CaptureStatus::ChangedDuringCapture && status != lastStatus) {
            writeLog(std::string("menu: ") + diagnostic::describe(status));
            lastStatus = status;
        }
        if (status != diagnostic::CaptureStatus::Ok) {
            previousSnapshot.reset();
            return;
        }
        if (!tableSaved) {
            saveTable();
        }
        // The game's preview can outlast one capture, so a row is only kept if
        // the previous poll saw the same values.
        const bool isStable = previousSnapshot && *previousSnapshot == snapshot;
        const bool isNew = !savedSnapshot || !(*savedSnapshot == snapshot);
        previousSnapshot = snapshot;
        if (isStable && isNew && statRows < MaxStatRows) {
            appendStats(snapshot);
        }
    }

    void saveTable() {
        std::vector<std::uint8_t> table;
        const diagnostic::CaptureStatus status = diagnostic::captureTable(memory, imageBase, table);
        if (status != lastTableStatus) {
            writeLog(std::string("table: ") + diagnostic::describe(status));
            lastTableStatus = status;
        }
        if (status != diagnostic::CaptureStatus::Ok) {
            return;
        }

        const std::filesystem::path target = directory / L"levelup-table.csv";
        const std::filesystem::path partial = directory / L"levelup-table.csv.tmp";
        std::ofstream file(partial, std::ios::binary | std::ios::trunc);
        file << diagnostic::formatTableCsv(table);
        file.close();
        if (!file || MoveFileExW(partial.c_str(), target.c_str(), MOVEFILE_REPLACE_EXISTING) == FALSE) {
            logWriteError("levelup-table.csv");
            return;
        }
        tableSaved = true;
        writeLog("SAVED: levelup-table.csv");
    }

    void logWriteError(const std::string& fileName) {
        if (!writeErrorLogged) {
            writeLog("ERROR: could not write " + fileName);
            writeErrorLogged = true;
        }
    }

    void appendStats(const diagnostic::StatSnapshot& snapshot) {
        const bool isFirst = statRows == 0;
        std::ofstream file(directory / L"levelup-stats.csv",
                           std::ios::binary | (isFirst ? std::ios::trunc : std::ios::app));
        if (isFirst) {
            file << diagnostic::statsCsvHeader();
        }
        file << diagnostic::formatStatsCsvRow(snapshot);
        file.close();
        if (!file) {
            logWriteError("levelup-stats.csv");
            return;
        }
        ++statRows;
        savedSnapshot = snapshot;
    }

    std::filesystem::path directory;
    std::ofstream log;
    native::ProcessMemoryReader memory;
    std::uintptr_t imageBase = reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr));
    std::optional<diagnostic::CaptureStatus> lastStatus;
    std::optional<diagnostic::CaptureStatus> lastTableStatus;
    std::optional<diagnostic::StatSnapshot> previousSnapshot;
    std::optional<diagnostic::StatSnapshot> savedSnapshot;
    bool tableSaved = false;
    bool writeErrorLogged = false;
    int statRows = 0;
};

DWORD WINAPI runDiagnostic(LPVOID module) noexcept {
    try {
        Diagnostic diagnostic(native::modulePath(module).parent_path());
        try {
            diagnostic.run();
        } catch (const std::exception& error) {
            diagnostic.writeLog(std::string("STOPPED: ") + error.what());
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
        // The thread runs code from this module, so it must never be unloaded.
        HMODULE pinned = nullptr;
        if (GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN,
                               reinterpret_cast<LPCWSTR>(&runDiagnostic), &pinned) == FALSE) {
            return TRUE;
        }
        const HANDLE thread = CreateThread(nullptr, 0u, runDiagnostic, instance, 0u, nullptr);
        if (thread != nullptr) {
            CloseHandle(thread);
        }
    }
    return TRUE;
}
