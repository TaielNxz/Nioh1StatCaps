#pragma once

#include "game/LevelUpLayout.h"

#include <cstdint>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

namespace nioh::statcaps::tools {

// Rebuilds the raw table from a levelup-table.csv captured with the diagnostic.
inline bool loadTable(const char* path, std::vector<std::uint8_t>& table) {
    std::ifstream file(path);
    std::string line;
    if (!std::getline(file, line)) {
        return false;
    }
    table.assign(game::LevelUpTableSize, 0u);
    for (std::size_t row = 0u; row < game::LevelUpRowCount; ++row) {
        if (!std::getline(file, line)) {
            return false;
        }
        std::istringstream cells(line);
        std::size_t rowValue = 0u;
        if (!(cells >> rowValue) || rowValue != row) {
            return false;
        }
        for (std::size_t column = game::FirstColumnOffset; column <= game::LastColumnOffset; column += 2u) {
            char comma = '\0';
            std::uint16_t cell = 0u;
            if (!(cells >> comma >> cell) || comma != ',') {
                return false;
            }
            std::memcpy(table.data() + game::levelUpCellOffset(row, column), &cell, sizeof(cell));
        }
    }
    return true;
}

} // namespace nioh::statcaps::tools
