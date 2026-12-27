#pragma once

#include "caps/EffectCatalog.h"
#include "diagnostic/MemoryReader.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

namespace nioh::statcaps::diagnostic {

using TextColor = std::array<std::uint32_t, 4>; // One per corner, red in the lowest byte

struct TextState {
    TextColor color{};
    bool isVisible = false;
    // The game reads the colour of these texts on every frame. The others only
    // take a new colour when the game rebuilds their image.
    bool isDrawnDirectly = false;
};

// Numbers of the right-hand panel, where the game shows what each effect is worth.
class PanelTexts {
public:
    enum Column : std::size_t { Current, New, Increase, ColumnCount };

    // Finds every number by name, as the game does. If one is missing, nothing is
    // usable. Walks the whole menu, so the result should be kept while it is open.
    static std::optional<PanelTexts> find(const MemoryReader& memory,
                                          std::uintptr_t imageBase,
                                          std::uintptr_t menuLayout);

    // Empty if the text is no longer the one that was found.
    std::optional<TextState> read(const MemoryReader& memory, caps::Effect effect, Column column) const noexcept;

    std::uintptr_t colorAddress(caps::Effect effect, Column column) const noexcept;

private:
    struct Text {
        std::uintptr_t address = 0u;
        std::uintptr_t name = 0u;
    };

    const Text& textOf(caps::Effect effect, Column column) const noexcept;

    std::uintptr_t textVtable = 0u;
    std::array<Text, caps::EffectCount * ColumnCount> texts{};
};

} // namespace nioh::statcaps::diagnostic
