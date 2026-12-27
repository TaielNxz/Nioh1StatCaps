#pragma once

#include "diagnostic/MemoryReader.h"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>

namespace nioh::statcaps::diagnostic {

// A text or image of one of the game's menus.
struct PaneReference {
    std::uintptr_t address = 0u;
    std::uintptr_t name = 0u;
};

// Table with the names of a menu's components. The position of a name in it is
// the component id that the game's code uses.
std::optional<std::uintptr_t> findNameTable(const MemoryReader& memory,
                                            std::uintptr_t imageBase,
                                            std::uintptr_t menuLayout);

// Both are empty if the name cannot be read.
std::string readPaneName(const MemoryReader& memory, std::uintptr_t address);
std::string readComponentName(const MemoryReader& memory, std::uintptr_t nameTable, std::uint32_t component);

// Visits the menu's panes in the game's order until the visitor returns false.
// Fails if a pane cannot be read before that.
bool visitPanes(const MemoryReader& memory,
                std::uintptr_t menuLayout,
                const std::function<bool(const PaneReference&)>& visitor);

} // namespace nioh::statcaps::diagnostic
