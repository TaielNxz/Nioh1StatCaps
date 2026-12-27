#include "diagnostic/PanelTexts.h"

#include "diagnostic/MenuPanes.h"
#include "game/PanelLayout.h"

#include <algorithm>
#include <string>
#include <vector>

namespace nioh::statcaps::diagnostic {

std::optional<PanelTexts> PanelTexts::find(const MemoryReader& memory,
                                           std::uintptr_t imageBase,
                                           std::uintptr_t menuLayout) {
    const std::optional<std::uintptr_t> nameTable =
        menuLayout == 0u ? std::nullopt : findNameTable(memory, imageBase, menuLayout);
    if (!nameTable) {
        return std::nullopt;
    }

    PanelTexts panel;
    panel.textVtable = imageBase + game::TextPaneVtableRva;
    std::vector<std::string> names(panel.texts.size());
    for (std::size_t effect = 0u; effect < caps::EffectCount; ++effect) {
        for (std::size_t column = 0u; column < ColumnCount; ++column) {
            std::string& name = names[effect * ColumnCount + column];
            name = readComponentName(memory, *nameTable,
                                     game::PanelColumnIds[column] + game::panelRow(static_cast<caps::Effect>(effect)));
            if (name.empty()) {
                return std::nullopt;
            }
        }
    }

    std::size_t missing = names.size();
    const bool isRead = visitPanes(memory, menuLayout, [&](const PaneReference& pane) {
        const auto match = std::find(names.begin(), names.end(), readPaneName(memory, pane.name));
        if (match != names.end() && !match->empty()) {
            std::uintptr_t vtable = 0u;
            if (!readPointer(memory, pane.address, vtable) || vtable != panel.textVtable) {
                return false;
            }
            panel.texts[static_cast<std::size_t>(match - names.begin())] = pane;
            match->clear(); // The game keeps the first one with each name.
            --missing;
        }
        return missing > 0u;
    });
    return isRead && missing == 0u ? std::optional<PanelTexts>(panel) : std::nullopt;
}

std::optional<TextState> PanelTexts::read(const MemoryReader& memory,
                                          caps::Effect effect,
                                          Column column) const noexcept {
    const PaneReference& text = textOf(effect, column);
    std::uintptr_t vtable = 0u;
    std::uintptr_t name = 0u;
    std::uint32_t flags = 0u;
    TextState state;
    if (!readPointer(memory, text.address, vtable) || vtable != textVtable ||
        !readPointer(memory, text.address + game::PaneNameOffset, name) || name != text.name ||
        !readValue(memory, text.address + game::PaneFlagsOffset, flags) ||
        !readValue(memory, text.address + game::TextColorOffset, state.color)) {
        return std::nullopt;
    }
    state.isVisible = (flags & game::PaneHiddenFlag) == 0u;
    state.isDrawnDirectly = (flags & game::TextDirectFlag) != 0u;
    return state;
}

std::uintptr_t PanelTexts::colorAddress(caps::Effect effect, Column column) const noexcept {
    return textOf(effect, column).address + game::TextColorOffset;
}

const PaneReference& PanelTexts::textOf(caps::Effect effect, Column column) const noexcept {
    return texts[static_cast<std::size_t>(effect) * ColumnCount + column];
}

} // namespace nioh::statcaps::diagnostic
