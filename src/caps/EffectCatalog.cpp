#include "caps/EffectCatalog.h"

#include "game/LevelUpLayout.h"

#include <cstring>

namespace nioh::statcaps::caps {

const char* describe(Stat stat) noexcept {
    constexpr std::array<const char*, game::StatCount> Names{
        "Body", "Heart", "Stamina", "Strength", "Skill", "Dexterity", "Magic", "Spirit"};
    const auto index = static_cast<std::size_t>(stat);
    return index < Names.size() ? Names[index] : "unknown";
}

const char* describe(Effect effect) noexcept {
    switch (effect) {
    case Effect::Life:
        return "life";
    case Effect::Ki:
        return "Ki";
    case Effect::EquipWeight:
        return "equipment weight";
    case Effect::KiPulse:
        return "Ki pulse";
    case Effect::NinjutsuPower:
        return "ninjutsu power";
    case Effect::NinjutsuCapacity:
        return "ninjutsu capacity";
    case Effect::OnmyoPower:
        return "onmyo power";
    case Effect::OnmyoCapacity:
        return "onmyo capacity";
    case Effect::GuardianSpiritBond:
        return "guardian spirit bond";
    case Effect::YokaiRealmResistance:
        return "yokai realm resistance";
    }
    return "unknown";
}

CapCurve makeCurve(const std::vector<std::uint8_t>& table, const EffectSource& source, std::size_t statLimit) {
    std::vector<std::uint16_t> values;
    if (table.size() == game::LevelUpTableSize && statLimit < game::LevelUpRowCount) {
        values.resize(statLimit + 1u);
        for (std::size_t value = 0u; value <= statLimit; ++value) {
            std::memcpy(&values[value], table.data() + game::levelUpCellOffset(value, source.columnOffset),
                        sizeof(std::uint16_t));
        }
    }
    return CapCurve(values, statLimit);
}

} // namespace nioh::statcaps::caps
