#pragma once

#include "TestSupport.h"

#include <cstdint>

// Memory of an invented game with the level-up menu open.
namespace nioh::statcaps::test::fake {

constexpr std::uintptr_t ImageBase = 0x140000000u;
constexpr std::uintptr_t MenuManager = 0x10000000u;
constexpr std::uintptr_t Menu = 0x11000000u;
constexpr std::uintptr_t Help = 0x12000000u;
constexpr std::uintptr_t Confirm = 0x13000000u;
constexpr std::uintptr_t SaveData = 0x20000000u;
constexpr std::uintptr_t Player = 0x30000000u;
constexpr std::uintptr_t Params = 0x31000000u;
constexpr std::uintptr_t DatabaseManager = 0x40000000u;
constexpr std::uintptr_t Resource = 0x41000000u;
constexpr std::uintptr_t Table = 0x42000000u;

// Offsets are written as literals so a wrong constant in the layout is caught.
inline FakeMemory makeGame() {
    FakeMemory memory;
    memory.map(ImageBase + 0x1871720u, 8u);
    memory.map(ImageBase + 0x189F400u, 16u);
    memory.map(ImageBase + 0x18A0490u, 8u);
    memory.map(MenuManager, 311u * 8u);
    memory.map(Menu, 0xC0u);
    memory.map(Help, 0x8B8u);
    memory.map(Confirm, 0x88u);
    memory.map(SaveData, 0x169300u);
    memory.map(Player, 0x250u);
    memory.map(Params, 0xC00u);
    memory.map(DatabaseManager, 0x100u);
    memory.map(Resource, 0x468u);
    memory.map(Table, 88008u);

    memory.write(ImageBase + 0x189F400u, MenuManager);
    memory.write(ImageBase + 0x189F408u, SaveData);
    memory.write(ImageBase + 0x18A0490u, Player);
    memory.write(ImageBase + 0x1871720u, DatabaseManager);
    memory.write(MenuManager + 0xA8u, Menu);
    memory.write(Menu, ImageBase + 0x1264A90u);
    memory.write(Menu + 0x60u, std::int32_t{3});
    memory.write(MenuManager + 0x2D0u, Help);
    memory.write(Help, ImageBase + 0x12520A0u);
    memory.write(MenuManager + 0x4A0u, Confirm);
    memory.write(Confirm, ImageBase + 0x12A3100u);
    memory.write(Player + 0x240u, Params);
    memory.write(Params + 0x9D8u, std::uint32_t{1234u});
    memory.write(DatabaseManager + 0x58u, Resource);
    memory.write(Resource + 0x428u, Table);

    memory.write(SaveData + 0xAE5C4u, std::int32_t{50});
    memory.write(Menu + 0x70u, std::int32_t{51});
    for (std::int32_t stat = 0; stat < 8; ++stat) {
        memory.write(SaveData + 0xAE5C8u + 4u * stat, 10 + stat);
        memory.write(Menu + 0x74u + 4u * stat, 10 + stat + (stat == 6 ? 1 : 0));
    }
    // Every cell encodes its own row and column.
    for (std::uint32_t row = 0u; row < 1000u; ++row) {
        for (std::uint32_t column = 0u; column < 44u; ++column) {
            memory.write(Table + 8u + 88u * row + 2u * column, static_cast<std::uint16_t>(row * 44u + column));
        }
    }
    return memory;
}

} // namespace nioh::statcaps::test::fake
