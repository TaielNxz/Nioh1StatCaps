#include "overlay/IconSettings.h"

#include <algorithm>
#include <fstream>
#include <string_view>

namespace nioh::statcaps::overlay {

namespace {

std::string normalize(std::string_view text) {
    constexpr std::string_view blanks = " \t\r";
    const std::size_t first = text.find_first_not_of(blanks);
    if (first == std::string_view::npos) {
        return {};
    }
    std::string result(text.substr(first, text.find_last_not_of(blanks) - first + 1u));
    std::transform(result.begin(), result.end(), result.begin(),
                   [](char letter) { return letter >= 'A' && letter <= 'Z' ? static_cast<char>(letter + 32) : letter; });
    return result;
}

bool parseColor(const std::string& value, std::uint32_t& tint) {
    if (value.size() != 7u || value[0] != '#' || value.find_first_not_of("0123456789abcdef", 1u) != std::string::npos) {
        return false;
    }
    const unsigned long color = std::stoul(value.substr(1u), nullptr, 16);
    tint = packColor((color >> 16u) & 0xFFu, (color >> 8u) & 0xFFu, color & 0xFFu);
    return true;
}

bool parseColorMode(const std::string& value, ColorMode& mode) {
    if (value != "raised" && value != "always") {
        return false;
    }
    mode = value == "raised" ? ColorMode::WhenRaised : ColorMode::Always;
    return true;
}

bool applyLine(const std::string& line, IconSettings& settings) {
    const std::size_t separator = line.find('=');
    if (separator == std::string::npos) {
        return false;
    }
    const std::string key = normalize(std::string_view(line).substr(0u, separator));
    const std::string value = normalize(std::string_view(line).substr(separator + 1u));
    if (key == "colormode") {
        return parseColorMode(value, settings.colorMode);
    }
    if (key == "idlecolor") {
        return parseColor(value, settings.idleTint);
    }
    if (key == "fullcolor") {
        return parseColor(value, settings.fullTint);
    }
    if (key == "reducedcolor") {
        return parseColor(value, settings.reducedTint);
    }
    if (key == "minimalcolor") {
        return parseColor(value, settings.minimalTint);
    }
    return key == "cappedcolor" && parseColor(value, settings.cappedTint);
}

} // namespace

std::uint32_t IconSettings::tintFor(caps::CapBand band, bool isRaised) const noexcept {
    if (colorMode == ColorMode::WhenRaised && !isRaised) {
        return idleTint;
    }
    switch (band) {
    case caps::CapBand::Full:
        return fullTint;
    case caps::CapBand::Reduced:
        return reducedTint;
    case caps::CapBand::Minimal:
        return minimalTint;
    case caps::CapBand::Capped:
        return cappedTint;
    }
    return idleTint;
}

LoadedSettings parseIconSettings(std::istream& input) {
    LoadedSettings loaded;
    int problems = 0;
    int firstProblem = 0;
    std::string line;
    for (int number = 1; std::getline(input, line); ++number) {
        if (number == 1 && line.rfind("\xEF\xBB\xBF", 0u) == 0u) {
            line.erase(0u, 3u);
        }
        line = normalize(line);
        if (line.empty() || line[0] == ';' || line[0] == '#' || applyLine(line, loaded.settings)) {
            continue;
        }
        firstProblem = problems++ == 0 ? number : firstProblem;
    }
    loaded.report = problems == 0 ? "settings: loaded"
                                  : "settings: " + std::to_string(problems) + " line(s) ignored, first at line " +
                                        std::to_string(firstProblem);
    return loaded;
}

LoadedSettings loadIconSettings(const std::filesystem::path& file) {
    std::ifstream input(file);
    if (!input) {
        return {IconSettings{}, "settings: file not found, using the defaults"};
    }
    return parseIconSettings(input);
}

} // namespace nioh::statcaps::overlay
