#include "diagnostic/CaptureReport.h"

#include <cstdio>
#include <cstring>

namespace nioh::statcaps::diagnostic {

namespace {

std::string hexOffset(std::size_t offset) {
    char text[16]{};
    std::snprintf(text, sizeof(text), "0x%02zX", offset);
    return text;
}

void appendValues(std::string& row, const StatValues& values) {
    row += "," + std::to_string(values.level);
    for (const std::int32_t stat : values.stats) {
        row += "," + std::to_string(stat);
    }
}

} // namespace

std::string formatTableCsv(const std::vector<std::uint8_t>& table) {
    if (table.size() != game::LevelUpTableSize) {
        return {};
    }

    std::string csv = "value";
    for (std::size_t column = game::FirstColumnOffset; column <= game::LastColumnOffset; column += 2u) {
        csv += "," + hexOffset(column);
    }
    csv += "\n";

    for (std::size_t value = 0u; value < game::LevelUpRowCount; ++value) {
        csv += std::to_string(value);
        for (std::size_t column = game::FirstColumnOffset; column <= game::LastColumnOffset; column += 2u) {
            std::uint16_t cell = 0u;
            std::memcpy(&cell, table.data() + game::levelUpCellOffset(value, column), sizeof(cell));
            csv += "," + std::to_string(cell);
        }
        csv += "\n";
    }
    return csv;
}

std::string statsCsvHeader() {
    std::string header = "limit";
    for (const char* group : {"confirmed", "pending"}) {
        header += std::string(",") + group + "_level";
        for (std::size_t index = 1u; index <= game::StatCount; ++index) {
            header += std::string(",") + group + "_stat" + std::to_string(index);
        }
    }
    for (const std::size_t offset : ParamOffsets) {
        header += ",param_" + hexOffset(offset);
    }
    return header + "\n";
}

std::string formatStatsCsvRow(const StatSnapshot& snapshot) {
    std::string row = std::to_string(snapshot.statLimit);
    appendValues(row, snapshot.confirmed);
    appendValues(row, snapshot.pending);
    for (std::size_t index = 0u; index < ParamOffsets.size(); ++index) {
        row += ",";
        if (snapshot.params) {
            row += std::to_string((*snapshot.params)[index]);
        }
    }
    return row + "\n";
}

} // namespace nioh::statcaps::diagnostic
