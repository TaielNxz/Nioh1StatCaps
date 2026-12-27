#include "diagnostic/PanelTexts.h"

#include "game/PanelLayout.h"

#include <algorithm>
#include <string>
#include <vector>

namespace nioh::statcaps::diagnostic {

namespace {

constexpr int MaxTreeDepth = 64;
constexpr std::size_t MaxPanes = 8192u;
constexpr std::size_t MaxNameLength = 128u;

// Lower bound in one of the game's std::map trees, then a check for equality.
bool findInTree(const MemoryReader& memory,
                std::uintptr_t head,
                std::size_t keyOffset,
                std::int32_t key,
                std::uintptr_t& found) noexcept {
    std::uintptr_t node = 0u;
    if (!readPointer(memory, head + game::TreeParentOffset, node)) {
        return false;
    }
    found = 0u;
    std::int32_t foundKey = 0;
    for (int depth = 0; depth < MaxTreeDepth; ++depth) {
        std::uint8_t isNil = 0u;
        if (!readValue(memory, node + game::TreeIsNilOffset, isNil)) {
            return false;
        }
        if (isNil != 0u) {
            return found != 0u && foundKey == key;
        }
        std::int32_t nodeKey = 0;
        if (!readValue(memory, node + keyOffset, nodeKey)) {
            return false;
        }
        const bool isBelow = nodeKey < key;
        if (!isBelow) {
            found = node;
            foundKey = nodeKey;
        }
        if (!readPointer(memory, node + (isBelow ? game::TreeRightOffset : game::TreeLeftOffset), node)) {
            return false;
        }
    }
    return false;
}

// Table with the names of the menu's components.
bool findNameTable(const MemoryReader& memory,
                   std::uintptr_t imageBase,
                   std::uintptr_t menuLayout,
                   std::uintptr_t& nameTable) noexcept {
    std::int32_t layoutId = 0;
    std::uintptr_t indexTrees = 0u;
    std::uintptr_t indexHead = 0u;
    std::uintptr_t indexNode = 0u;
    std::int32_t resourceIndex = 0;
    std::uintptr_t resourceTree = 0u;
    std::uintptr_t resourceHead = 0u;
    std::uintptr_t resourceNode = 0u;
    std::uintptr_t resource = 0u;
    std::uintptr_t data = 0u;
    return readValue(memory, menuLayout, layoutId) &&
           readPointer(memory, imageBase + game::LayoutIndexRva, indexTrees) &&
           readPointer(memory, indexTrees + game::LayoutIndexTreeOffset, indexHead) &&
           findInTree(memory, indexHead, game::LayoutIndexKeyOffset, layoutId, indexNode) &&
           readValue(memory, indexNode + game::LayoutIndexValueOffset, resourceIndex) && resourceIndex >= 0 &&
           resourceIndex < game::LayoutResourceCount &&
           readPointer(memory, imageBase + game::LayoutResourcesRva, resourceTree) &&
           readPointer(memory, resourceTree, resourceHead) &&
           findInTree(memory, resourceHead, game::LayoutResourceKeyOffset, resourceIndex, resourceNode) &&
           readPointer(memory, resourceNode + game::LayoutResourceValueOffset, resource) &&
           readPointer(memory, resource + game::ResourceNamesOffset, data) &&
           readPointer(memory, data + game::ResourceNamesDataOffset, nameTable);
}

// Read in aligned pieces so that it never touches the page after the text.
std::string readName(const MemoryReader& memory, std::uintptr_t address) {
    std::string name;
    while (name.size() < MaxNameLength) {
        std::array<char, 16> piece{};
        const std::size_t length = piece.size() - address % piece.size();
        if (!memory.read(address, piece.data(), length)) {
            return {};
        }
        const auto end = std::find(piece.begin(), piece.begin() + length, '\0');
        name.append(piece.begin(), end);
        if (end != piece.begin() + length) {
            return name;
        }
        address += length;
    }
    return {};
}

std::string readComponentName(const MemoryReader& memory, std::uintptr_t nameTable, std::uint32_t component) {
    std::uint32_t count = 0u;
    std::uint32_t offset = 0u;
    if (!readValue(memory, nameTable + 4u, count) || component >= count ||
        !readValue(memory, nameTable + (std::uintptr_t{component} + 2u) * 4u, offset)) {
        return {};
    }
    return readName(memory, nameTable + offset + (std::uintptr_t{count} + 2u) * 4u);
}

} // namespace

std::optional<PanelTexts> PanelTexts::find(const MemoryReader& memory,
                                           std::uintptr_t imageBase,
                                           std::uintptr_t menuLayout) {
    std::uintptr_t nameTable = 0u;
    std::uintptr_t view = 0u;
    std::uintptr_t container = 0u;
    std::uintptr_t node = 0u;
    if (menuLayout == 0u || !findNameTable(memory, imageBase, menuLayout, nameTable) ||
        !readPointer(memory, menuLayout + game::LayoutViewOffset, view) ||
        !readPointer(memory, view + game::ViewContainerOffset, container) ||
        !readPointer(memory, container + game::ContainerFirstOffset, node)) {
        return std::nullopt;
    }

    PanelTexts panel;
    panel.textVtable = imageBase + game::TextPaneVtableRva;
    std::vector<std::string> names(panel.texts.size());
    for (std::size_t effect = 0u; effect < caps::EffectCount; ++effect) {
        for (std::size_t column = 0u; column < ColumnCount; ++column) {
            std::string& name = names[effect * ColumnCount + column];
            name = readComponentName(memory, nameTable,
                                     game::PanelColumnIds[column] + game::panelRow(static_cast<caps::Effect>(effect)));
            if (name.empty()) {
                return std::nullopt;
            }
        }
    }

    std::size_t missing = names.size();
    const std::uintptr_t end = container + game::ContainerEndOffset;
    for (std::size_t visited = 0u; node != end && missing > 0u && visited < MaxPanes; ++visited) {
        Text text;
        if (!readPointer(memory, node + game::NodePaneOffset, text.address) ||
            !readPointer(memory, text.address + game::PaneNameOffset, text.name)) {
            return std::nullopt;
        }
        const auto match = std::find(names.begin(), names.end(), readName(memory, text.name));
        if (match != names.end() && !match->empty()) {
            std::uintptr_t vtable = 0u;
            if (!readPointer(memory, text.address, vtable) || vtable != panel.textVtable) {
                return std::nullopt;
            }
            panel.texts[static_cast<std::size_t>(match - names.begin())] = text;
            match->clear(); // The game keeps the first one with each name.
            --missing;
        }
        if (!readPointer(memory, node + game::NodeNextOffset, node)) {
            return std::nullopt;
        }
    }
    return missing == 0u ? std::optional<PanelTexts>(panel) : std::nullopt;
}

std::optional<TextState> PanelTexts::read(const MemoryReader& memory,
                                          caps::Effect effect,
                                          Column column) const noexcept {
    const Text& text = textOf(effect, column);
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

const PanelTexts::Text& PanelTexts::textOf(caps::Effect effect, Column column) const noexcept {
    return texts[static_cast<std::size_t>(effect) * ColumnCount + column];
}

} // namespace nioh::statcaps::diagnostic
