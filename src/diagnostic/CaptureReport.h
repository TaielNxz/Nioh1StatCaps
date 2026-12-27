#pragma once

#include "diagnostic/LevelUpCapture.h"

#include <cstdint>
#include <string>
#include <vector>

namespace nioh::statcaps::diagnostic {

// One row per stat value and one column per table offset (0x08 to 0x5E).
// Returns an empty string if the table does not have the expected size.
std::string formatTableCsv(const std::vector<std::uint8_t>& table);

std::string statsCsvHeader();
std::string formatStatsCsvRow(const StatSnapshot& snapshot);

} // namespace nioh::statcaps::diagnostic
