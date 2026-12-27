#pragma once

#include "caps/CapCurve.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace nioh::statcaps::caps {

// In the order used by the game's menu and memory.
enum class Stat : std::size_t { Body, Heart, Stamina, Strength, Skill, Dexterity, Magic, Spirit };

enum class Effect {
    Life,
    Ki,
    EquipWeight,
    KiPulse,
    NinjutsuPower,
    NinjutsuCapacity,
    OnmyoPower,
    OnmyoCapacity,
    GuardianSpiritBond,
    YokaiRealmResistance
};

constexpr std::size_t EffectCount = static_cast<std::size_t>(Effect::YokaiRealmResistance) + 1u;

struct EffectSource {
    Stat stat;
    Effect effect;
    std::size_t columnOffset;
};

// Checked against the game's menu on 2026-12-27. Attack (depends on the weapon)
// and paralysis resistance (origin unknown) are left out on purpose. The order is
// that of the icons: with three in a row, the one no other stat shares goes in the
// middle, to leave room for the values under the other two.
constexpr std::array<EffectSource, 16> EffectSources{{
    {Stat::Body, Effect::Life, 0x18u},
    {Stat::Heart, Effect::Ki, 0x20u},
    {Stat::Stamina, Effect::Life, 0x28u},
    {Stat::Stamina, Effect::EquipWeight, 0x2Au},
    {Stat::Strength, Effect::EquipWeight, 0x30u},
    {Stat::Strength, Effect::KiPulse, 0x32u},
    {Stat::Skill, Effect::NinjutsuPower, 0x3Au},
    {Stat::Skill, Effect::KiPulse, 0x3Cu},
    {Stat::Dexterity, Effect::NinjutsuPower, 0x42u},
    {Stat::Dexterity, Effect::NinjutsuCapacity, 0x44u},
    {Stat::Magic, Effect::OnmyoPower, 0x4Cu},
    {Stat::Magic, Effect::OnmyoCapacity, 0x4Eu},
    {Stat::Magic, Effect::YokaiRealmResistance, 0x54u},
    {Stat::Spirit, Effect::OnmyoPower, 0x58u},
    {Stat::Spirit, Effect::GuardianSpiritBond, 0x56u},
    {Stat::Spirit, Effect::YokaiRealmResistance, 0x5Au},
}};

const char* describe(Stat stat) noexcept;
const char* describe(Effect effect) noexcept;

// table is the raw level-up table as captured from the game. The result is not
// valid if the table does not have the expected size.
CapCurve makeCurve(const std::vector<std::uint8_t>& table, const EffectSource& source, std::size_t statLimit);

} // namespace nioh::statcaps::caps
