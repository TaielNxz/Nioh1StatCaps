#include "diagnostic/MenuPanes.h"

#include "game/PanelLayout.h"

#include <algorithm>
#include <array>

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

} // namespace

std::optional<std::uintptr_t> findNameTable(const MemoryReader& memory,
                                            std::uintptr_t imageBase,
                                            std::uintptr_t menuLayout) {
    std::uintptr_t nameTable = 0u;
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
    const bool isFound =
        readValue(memory, menuLayout, layoutId) &&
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
    return isFound ? std::optional<std::uintptr_t>(nameTable) : std::nullopt;
}

// Read in aligned pieces so that it never touches the page after the text.
std::string readPaneName(const MemoryReader& memory, std::uintptr_t address) {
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
    return readPaneName(memory, nameTable + offset + (std::uintptr_t{count} + 2u) * 4u);
}

bool visitPanes(const MemoryReader& memory,
                std::uintptr_t menuLayout,
                const std::function<bool(const PaneReference&)>& visitor) {
    std::uintptr_t view = 0u;
    std::uintptr_t container = 0u;
    std::uintptr_t node = 0u;
    if (!readPointer(memory, menuLayout + game::LayoutViewOffset, view) ||
        !readPointer(memory, view + game::ViewContainerOffset, container) ||
        !readPointer(memory, container + game::ContainerFirstOffset, node)) {
        return false;
    }
    const std::uintptr_t end = container + game::ContainerEndOffset;
    for (std::size_t visited = 0u; node != end && visited < MaxPanes; ++visited) {
        PaneReference pane;
        if (!readPointer(memory, node + game::NodePaneOffset, pane.address) ||
            !readPointer(memory, pane.address + game::PaneNameOffset, pane.name)) {
            return false;
        }
        if (!visitor(pane)) {
            return true;
        }
        if (!readPointer(memory, node + game::NodeNextOffset, node)) {
            return false;
        }
    }
    return true;
}

} // namespace nioh::statcaps::diagnostic
