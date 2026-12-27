#pragma once

#include "FakeGame.h"
#include "overlay/ColumnSpacer.h"
#include "overlay/NumberColors.h"

#include <cstdint>
#include <string>

// The right-hand panel of the invented game, with the 252 components of a menu.
namespace nioh::statcaps::test::fake {

constexpr std::uintptr_t Layout = 0x50000000u;
constexpr std::uintptr_t Trees = 0x51000000u;
constexpr std::uintptr_t Names = 0x52000000u;
constexpr std::uintptr_t Container = 0x53000000u;
constexpr std::uintptr_t Nodes = 0x54000000u;
constexpr std::uintptr_t Panes = 0x55000000u;
constexpr std::uintptr_t StatList = 0x56000000u;
constexpr std::uint32_t ComponentCount = 252u;
constexpr std::uint32_t White = 0xFFFFFFFFu;
constexpr std::uint32_t Blue = 0xFFFFB66Eu;

constexpr std::uintptr_t paneOf(std::uint32_t component) { return Panes + 0x400u * component; }

inline void setVisible(FakeMemory& memory, std::uint32_t component, bool isVisible) {
    memory.write(paneOf(component) + 0xECu, std::uint32_t{isVisible ? 0x80000u : 0x80040u});
}

inline std::uint32_t colorOf(const FakeMemory& memory, std::uint32_t component) {
    diagnostic::TextColor color{};
    require(memory.read(paneOf(component) + 0x168u, &color, sizeof(color)), "Unmapped colour");
    require(color[0] == color[1] && color[1] == color[2] && color[2] == color[3], "The corners must match");
    return color[0];
}

inline void setColor(FakeMemory& memory, std::uint32_t component, std::uint32_t color) {
    memory.write(paneOf(component) + 0x168u, diagnostic::TextColor{color, color, color, color});
}

// A tree of three nodes, so that both branches are used. The key searched is on
// the right or on the left of the root.
inline void addTree(FakeMemory& memory, std::uintptr_t head, std::size_t keyOffset, std::int32_t key, bool isRight) {
    memory.map(head, 0x200u);
    const std::uintptr_t root = head + 0x80u;
    const std::uintptr_t node = head + 0x100u;
    memory.write(head + 0x08u, root);
    memory.write(head + 0x19u, std::uint8_t{1u});
    memory.write(root, isRight ? head : node);
    memory.write(root + 0x10u, isRight ? node : head);
    memory.write(root + keyOffset, isRight ? key - 5 : key + 5);
    memory.write(node, head);
    memory.write(node + 0x10u, head);
    memory.write(node + keyOffset, key);
}

inline void addPanel(FakeMemory& memory) {
    constexpr std::int32_t LayoutId = 0x79747;
    constexpr std::int32_t ResourceIndex = 321;
    memory.map(ImageBase + 0x1766110u, 0x20u);
    memory.map(Trees, 0x100u);
    memory.map(Layout, 0x80u);
    addTree(memory, Trees + 0x1000u, 0x1Cu, LayoutId, true);
    addTree(memory, Trees + 0x2000u, 0x20u, ResourceIndex, false);
    memory.write(ImageBase + 0x1766128u, Trees);
    memory.write(Trees + 0x50u, Trees + 0x1000u);
    memory.write(Trees + 0x1100u + 0x20u, ResourceIndex);
    memory.write(ImageBase + 0x1766110u, Trees + 0x80u);
    memory.write(Trees + 0x80u, Trees + 0x2000u);

    memory.map(Trees + 0x3000u, 0x100u);
    memory.map(Trees + 0x4000u, 0x430u);
    memory.write(Trees + 0x2100u + 0x28u, Trees + 0x3000u);
    memory.write(Trees + 0x3000u + 0xD8u, Trees + 0x4000u);
    memory.write(Trees + 0x4000u + 0x428u, Names);

    memory.write(Menu + 0xB0u, Layout);
    memory.write(Layout, LayoutId);
    memory.write(Layout + 0x28u, Container);
    memory.map(Container, 0x200u);
    memory.write(Container + 0x28u, Container + 0x100u);
    memory.write(Container + 0x100u + 0x28u, Nodes);

    constexpr std::uint32_t NameSize = 24u;
    constexpr std::uint32_t NamesStart = (ComponentCount + 2u) * 4u;
    memory.map(Names, NamesStart + ComponentCount * NameSize);
    memory.write(Names + 4u, ComponentCount);
    memory.map(Nodes, 0x20u * ComponentCount);
    memory.map(Panes, 0x400u * ComponentCount);
    for (std::uint32_t component = 0u; component < ComponentCount; ++component) {
        const std::string name = "text_component_" + std::to_string(component);
        memory.write(Names + 8u + 4u * component, component * NameSize);
        for (std::uint32_t letter = 0u; letter < name.size(); ++letter) {
            memory.write(Names + NamesStart + component * NameSize + letter, name[letter]);
            memory.write(paneOf(component) + 0x300u + letter, name[letter]);
        }
        const std::uintptr_t node = Nodes + 0x20u * component;
        const bool isLast = component + 1u == ComponentCount;
        memory.write(node + 0x08u, isLast ? Container + 0x100u + 0x48u : node + 0x20u);
        memory.write(node + 0x10u, paneOf(component));
        memory.write(paneOf(component), ImageBase + 0x157EC78u);
        memory.write(paneOf(component) + 0xA8u, paneOf(component) + 0x300u);
        const bool isIncrease = component >= 0x81u && component <= 0x95u;
        setColor(memory, component, isIncrease ? Blue : White);
        setVisible(memory, component, component < 0x6Bu);
    }

    memory.map(StatList, 0x48u);
    memory.write(Menu + 0x68u, StatList);
    memory.write(StatList, ImageBase + 0x12693C0u);
    memory.write(StatList + 0x10u, std::int32_t{6});
}

// The two groups with the columns that move and the two numbers of the level, under
// a pane that is scaled while the menu opens. Without them, the panel is one the mod cannot spread.
constexpr std::uintptr_t ColumnMatrices = 0x58000000u;
constexpr std::uint32_t ColumnParent = 0x02u;
constexpr std::array<std::uint32_t, 4> ColumnGroups{0x1Fu, 0x28u, 0x34u, 0x35u};

constexpr std::array<float, 4> GameColumns{0.0f, 0.0f, -265.0f, -180.0f};
constexpr std::array<float, 4> SpreadColumns{-12.0f, -58.0f, -293.0f, -253.0f};

constexpr std::uintptr_t localXOf(std::uint32_t component) { return ColumnMatrices + 0x100u * component + 0x30u; }
constexpr std::uintptr_t screenXOf(std::uint32_t component) { return localXOf(component) + 0x80u; }

inline float readFloat(const FakeMemory& memory, std::uintptr_t address) {
    float value = 0.0f;
    require(memory.read(address, &value, sizeof(value)), "Unmapped position");
    return value;
}

// What the game does with the panes marked as moved.
inline void applyMoves(FakeMemory& memory, bool isForced = false) {
    const float scale = readFloat(memory, paneOf(ColumnParent) + 0xE4u);
    for (const std::uint32_t component : ColumnGroups) {
        std::uint32_t flags = 0u;
        memory.read(paneOf(component) + 0xECu, &flags, sizeof(flags));
        if (isForced || (flags & 0x10u) != 0u) {
            memory.write(screenXOf(component), readFloat(memory, localXOf(component)) * scale);
            memory.write(paneOf(component) + 0xECu, flags & ~std::uint32_t{0x10u});
        }
    }
}

inline void addColumns(FakeMemory& memory) {
    memory.map(ColumnMatrices, 0x100u * ComponentCount);
    for (const std::uint32_t component : {ColumnParent, ColumnGroups[0], ColumnGroups[1], ColumnGroups[2], ColumnGroups[3]}) {
        memory.write(paneOf(component), ImageBase + (component < 0x34u ? 0x1584910u : 0x157EC78u));
        memory.write(paneOf(component) + 0xB8u, paneOf(ColumnParent));
        memory.write(paneOf(component) + 0xD0u, localXOf(component) - 0x30u);
        memory.write(paneOf(component) + 0xC8u, screenXOf(component) - 0x30u);
        memory.write(paneOf(component) + 0xE4u, 1.0f);
        memory.write(localXOf(component), 0.0f);
    }
    for (std::size_t index = 0u; index < GameColumns.size(); ++index) {
        memory.write(localXOf(ColumnGroups[index]), GameColumns[index]);
    }
    applyMoves(memory, true);
}

inline std::array<float, 4> columnPositions(const FakeMemory& memory) {
    std::array<float, 4> positions{};
    for (std::size_t index = 0u; index < positions.size(); ++index) {
        positions[index] = readFloat(memory, localXOf(ColumnGroups[index]));
    }
    return positions;
}

struct FakeColumnWriter final : overlay::ColumnWriter {
    explicit FakeColumnWriter(FakeMemory& fakeMemory) : memory(fakeMemory) {}

    bool move(std::uintptr_t positionAddress, std::uintptr_t flagsAddress, float x) const noexcept override {
        ++moves;
        if (movesUntilFailure >= 0 && movesUntilFailure-- == 0) {
            return false; // Only once
        }
        memory.write(positionAddress, x);
        return requestUpdate(flagsAddress);
    }
    bool requestUpdate(std::uintptr_t flagsAddress) const noexcept override {
        ++requests;
        std::uint32_t flags = 0u;
        memory.read(flagsAddress, &flags, sizeof(flags));
        memory.write(flagsAddress, flags | 0x10u);
        return true;
    }

    FakeMemory& memory;
    mutable int moves = 0;
    mutable int requests = 0;
    mutable int movesUntilFailure = -1;
};

struct FakeColorWriter final : overlay::TextColorWriter {
    explicit FakeColorWriter(FakeMemory& fakeMemory) : memory(fakeMemory) {}

    bool write(std::uintptr_t address, const diagnostic::TextColor& color) const noexcept override {
        ++writes;
        if (isBroken) {
            return false;
        }
        memory.write(address, color);
        return true;
    }

    FakeMemory& memory;
    bool isBroken = false;
    mutable int writes = 0;
};

} // namespace nioh::statcaps::test::fake
