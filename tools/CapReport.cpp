// Prints the band changes of every effect from a levelup-table.csv captured with
// the diagnostic. Local tuning aid: neither its input nor its output belong in Git.
#include "TableCsv.h"
#include "caps/EffectCatalog.h"

#include <iostream>
#include <vector>

using namespace nioh::statcaps;

int main(int argc, char** argv) {
    std::vector<std::uint8_t> table;
    if (argc != 2 || !tools::loadTable(argv[1], table)) {
        std::cerr << "Usage: CapReport <levelup-table.csv>\n";
        return 2;
    }
    for (const std::size_t limit : {std::size_t{99u}, std::size_t{200u}}) {
        std::cout << "Stat limit " << limit << "\n";
        for (const caps::EffectSource& source : caps::EffectSources) {
            const caps::CapCurve curve = caps::makeCurve(table, source, limit);
            std::cout << "  " << caps::describe(source.stat) << " / " << caps::describe(source.effect) << ":";
            for (std::size_t value = caps::FirstStatValue; value < limit; value = curve.bandEndsAt(value)) {
                std::cout << "  " << value << " " << caps::describe(curve.bandAt(value));
            }
            std::cout << "\n";
        }
    }
    return 0;
}
