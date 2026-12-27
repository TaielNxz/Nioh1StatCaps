#pragma once

#include "caps/EffectCatalog.h"

#include <array>
#include <cstddef>
#include <cstdint>

// Texts of the level-up menu in Nioh 1: Complete Edition 1.24.8.0 (Steam, x64).
// Found statically (section 10 of research/menu-subida-nivel.md) and checked in
// game on 2026-12-27.
namespace nioh::statcaps::game {

// Component of a number: PanelColumnIds[column] + panelRow(effect). The columns
// are the current value, the new value and the increase.
constexpr std::array<std::uint32_t, 3> PanelColumnIds{0x55u, 0x6Bu, 0x81u};

constexpr std::uint32_t panelRow(caps::Effect effect) noexcept {
    switch (effect) {
    case caps::Effect::Life:
        return 0x00u;
    case caps::Effect::Ki:
        return 0x01u;
    case caps::Effect::EquipWeight:
        return 0x02u;
    case caps::Effect::KiPulse:
        return 0x09u;
    case caps::Effect::NinjutsuPower:
        return 0x0Bu;
    case caps::Effect::NinjutsuCapacity:
        return 0x0Cu;
    case caps::Effect::OnmyoPower:
        return 0x0Eu;
    case caps::Effect::OnmyoCapacity:
        return 0x0Fu;
    case caps::Effect::GuardianSpiritBond:
        return 0x11u;
    case caps::Effect::YokaiRealmResistance:
        return 0x14u;
    }
    return 0u;
}

// Global pointers used by 0xDD6C70 to turn a layout id into its resource.
constexpr std::uintptr_t LayoutIndexRva = 0x1766128u;
constexpr std::uintptr_t LayoutResourcesRva = 0x1766110u;
constexpr std::size_t LayoutIndexTreeOffset = 0x50u;
constexpr std::int32_t LayoutResourceCount = 0x149A;

// Nodes of the two trees (std::map).
constexpr std::size_t TreeLeftOffset = 0x00u;
constexpr std::size_t TreeParentOffset = 0x08u;
constexpr std::size_t TreeRightOffset = 0x10u;
constexpr std::size_t TreeIsNilOffset = 0x19u;
constexpr std::size_t LayoutIndexKeyOffset = 0x1Cu;
constexpr std::size_t LayoutIndexValueOffset = 0x20u;
constexpr std::size_t LayoutResourceKeyOffset = 0x20u;
constexpr std::size_t LayoutResourceValueOffset = 0x28u;

// Component names: [[resource + 0xD8] + 0x428].
constexpr std::size_t ResourceNamesOffset = 0xD8u;
constexpr std::size_t ResourceNamesDataOffset = 0x428u;

// Panes on screen: a linked list in [[layout + 0x28] + 0x28].
constexpr std::size_t LayoutViewOffset = 0x28u;
constexpr std::size_t ViewContainerOffset = 0x28u;
constexpr std::size_t ContainerFirstOffset = 0x28u;
constexpr std::size_t ContainerEndOffset = 0x48u;
constexpr std::size_t NodeNextOffset = 0x08u;
constexpr std::size_t NodePaneOffset = 0x10u;

// ktgl::scl::CTextBoxPane
constexpr std::uintptr_t TextPaneVtableRva = 0x157EC78u;
constexpr std::size_t PaneNameOffset = 0xA8u;
constexpr std::size_t PaneFlagsOffset = 0xECu;
constexpr std::uint32_t PaneMovedFlag = 0x10u; // The game applies the new position
constexpr std::uint32_t PaneHiddenFlag = 0x40u;
constexpr std::uint32_t TextDirectFlag = 0x80000u;
constexpr std::size_t TextColorOffset = 0x168u;

// Position of any pane. Found statically (section 11 of the report) and checked in
// game on 2026-12-27 (section 12).
constexpr std::size_t PaneParentOffset = 0xB8u;
constexpr std::size_t PaneScreenMatrixOffset = 0xC8u; // Pointers to 4x4 matrices
constexpr std::size_t PaneLocalMatrixOffset = 0xD0u;
constexpr std::size_t MatrixTranslationOffset = 0x30u;
constexpr std::size_t PaneSizeOffset = 0xD8u;        // Two int16
constexpr std::size_t PaneScaleOffset = 0xDCu;       // Two floats
constexpr std::size_t PaneScreenScaleOffset = 0xE4u; // Two floats
constexpr std::size_t PaneAnchorOffset = 0xF5u;      // One nibble per axis

// Each column of the eight stats hangs from one invisible group, and the numbers of
// the level are single texts (section 12). One unit is a pixel of a 1920 x 1080
// screen. spreadX is where the mod moves them: the level ends up aligned with the
// stats. The arrows are part of the panel's background, so they stay, and with
// them the current values.
constexpr std::uintptr_t GroupPaneVtableRva = 0x1584910u;

struct MovablePane {
    std::uint32_t component;
    std::uintptr_t vtableRva;
    float x;
    float spreadX;
};

constexpr std::array<MovablePane, 4> MovablePanes{{
    {0x1Fu, GroupPaneVtableRva, 0.0f, -12.0f},     // New values of the stats
    {0x28u, GroupPaneVtableRva, 0.0f, -58.0f},     // Increases of the stats
    {0x34u, TextPaneVtableRva, -265.0f, -293.0f},  // New level
    {0x35u, TextPaneVtableRva, -180.0f, -253.0f},  // Increase of the level
}};

} // namespace nioh::statcaps::game
