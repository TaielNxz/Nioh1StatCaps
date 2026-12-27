#include "overlay/IconSettings.h"

#include <algorithm>
#include <fstream>
#include <optional>
#include <string_view>
#include <utility>

namespace nioh::statcaps::overlay {

namespace {

constexpr int MaxOffset = 2000;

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

bool parseSwitch(const std::string& value, bool& isOn) {
    if (value != "on" && value != "off") {
        return false;
    }
    isOn = value == "on";
    return true;
}

bool parseNumber(const std::string& value, int lowest, int highest, int& number) {
    const std::size_t digits = value.find_first_not_of("+-") == 1u ? 1u : 0u;
    if (value.size() == digits || value.size() > digits + 4u ||
        value.find_first_not_of("0123456789", digits) != std::string::npos) {
        return false;
    }
    const int parsed = std::stoi(value);
    if (parsed < lowest || parsed > highest) {
        return false;
    }
    number = parsed;
    return true;
}

bool* findSwitch(const std::string& key, IconSettings& settings) {
    const std::pair<std::string_view, bool*> switches[]{
        {"enabled", &settings.isEnabled},
        {"icons", &settings.hasIcons},
        {"iconcolors", &settings.hasIconColors},
        {"sharedvalues", &settings.hasSharedValues},
        {"spreadcolumns", &settings.hasSpreadColumns},
        {"numbercolors", &settings.hasNumberColors},
        {"numbercappedvalue", &settings.marksCappedValue},
    };
    for (const auto& [name, isOn] : switches) {
        if (name == key) {
            return isOn;
        }
    }
    return nullptr;
}

// Empty for any other key.
std::optional<std::size_t> findEffect(const std::string& key) {
    constexpr std::array<std::string_view, caps::EffectCount> Names{
        "showlife",          "showki",         "showequipweight",   "showkipulse",            "showninjutsupower",
        "showninjutsucapacity", "showonmyopower", "showonmyocapacity", "showguardianspiritbond", "showyokairealmresistance"};
    const auto found = std::find(Names.begin(), Names.end(), key);
    return found == Names.end() ? std::nullopt
                                : std::optional<std::size_t>(static_cast<std::size_t>(found - Names.begin()));
}

std::uint32_t* findTint(const std::string& key, IconSettings& settings) {
    const std::pair<std::string_view, std::uint32_t*> tints[]{
        {"idlecolor", &settings.idleTint},
        {"fullcolor", &settings.fullTint},
        {"reducedcolor", &settings.reducedTint},
        {"minimalcolor", &settings.minimalTint},
        {"cappedcolor", &settings.cappedTint},
        {"numberfullcolor", &settings.numberFullTint},
        {"numberreducedcolor", &settings.numberReducedTint},
        {"numberminimalcolor", &settings.numberMinimalTint},
        {"numbercappedcolor", &settings.numberCappedTint},
    };
    for (const auto& [name, tint] : tints) {
        if (name == key) {
            return tint;
        }
    }
    return nullptr;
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
    if (key == "iconsize") {
        return parseNumber(value, 50, 200, settings.placement.sizePercent);
    }
    if (key == "iconoffsetx") {
        return parseNumber(value, -MaxOffset, MaxOffset, settings.placement.offsetX);
    }
    if (key == "iconoffsety") {
        return parseNumber(value, -MaxOffset, MaxOffset, settings.placement.offsetY);
    }
    if (bool* const isOn = findSwitch(key, settings)) {
        return parseSwitch(value, *isOn);
    }
    if (const std::optional<std::size_t> effect = findEffect(key)) {
        bool isShown = true;
        const bool isValid = parseSwitch(value, isShown);
        settings.hiddenEffects[*effect] = isValid ? !isShown : settings.hiddenEffects[*effect];
        return isValid;
    }
    std::uint32_t* const tint = findTint(key, settings);
    return tint != nullptr && parseColor(value, *tint);
}

} // namespace

std::uint32_t IconSettings::tintFor(caps::CapBand band, bool isRaised) const noexcept {
    if (!hasIconColors || (colorMode == ColorMode::WhenRaised && !isRaised)) {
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

std::uint32_t IconSettings::numberTintFor(caps::CapBand band) const noexcept {
    switch (band) {
    case caps::CapBand::Full:
        return numberFullTint;
    case caps::CapBand::Reduced:
        return numberReducedTint;
    case caps::CapBand::Minimal:
        return numberMinimalTint;
    case caps::CapBand::Capped:
        break;
    }
    return numberCappedTint;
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
