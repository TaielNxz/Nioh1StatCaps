#pragma once

#include "diagnostic/MemoryReader.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace nioh::statcaps::diagnostic {

// Records where the game places every text and image of the level-up menu: all of
// them the first time, and then only those that move, change size or are hidden.
class PaneRecorder {
public:
    // A pane that never stops moving must not fill the file.
    static constexpr int MaxRowsPerPane = 200;

    PaneRecorder(const MemoryReader& memoryReader, std::uintptr_t gameImageBase);

    static std::string csvHeader();

    // Rows for the panes that changed since the previous call. Empty if the menu
    // does not exist.
    std::string sample(std::uint64_t timeMs);

    // Zero until the menu is found. Grows each time the game creates it again.
    int openings() const noexcept { return openingCount; }

private:
    struct State {
        std::uintptr_t vtable = 0u;
        std::uintptr_t parent = 0u;
        std::uint32_t flags = 0u;
        std::uint8_t anchor = 0u;
        std::array<std::int16_t, 2> size{};
        std::array<float, 2> scale{};
        std::array<float, 2> screenScale{};
        std::array<float, 3> local{};
        std::array<float, 3> screen{};

        bool operator==(const State& other) const noexcept;
    };

    struct Pane {
        std::uintptr_t nameAddress = 0u;
        std::string name;
        int component = -1;
        std::optional<State> saved;
        int rows = 0;
    };

    bool startOpening(std::uintptr_t layout);
    std::optional<State> readState(std::uintptr_t address) const noexcept;
    Pane& paneAt(std::uintptr_t address, std::uintptr_t nameAddress);
    int componentAt(std::uintptr_t address) const;
    std::string formatRow(std::uint64_t timeMs, std::int32_t menuState, const Pane& pane, const State& state) const;

    const MemoryReader& memory;
    std::uintptr_t imageBase;
    std::uintptr_t currentLayout = 0u;
    int openingCount = 0;
    std::vector<std::string> componentNames;
    std::map<std::uintptr_t, Pane> panes;
};

} // namespace nioh::statcaps::diagnostic
