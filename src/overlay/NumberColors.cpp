#include "overlay/NumberColors.h"

#include <algorithm>
#include <utility>

namespace nioh::statcaps::overlay {

namespace {

using Column = diagnostic::PanelTexts::Column;

constexpr int SearchAttempts = 5;
constexpr int SearchRetryFrames = 30;
constexpr std::uint32_t AlphaMask = 0xFF000000u;

// Keeps the opacity of the game's text.
diagnostic::TextColor tinted(const diagnostic::TextColor& original, std::uint32_t tint) noexcept {
    diagnostic::TextColor result = original;
    for (std::uint32_t& corner : result) {
        corner = (corner & AlphaMask) | (tint & ~AlphaMask);
    }
    return result;
}

} // namespace

EffectBands bandsOfRaisedStats(const std::vector<caps::CapCurve>& curves,
                               const diagnostic::MenuStats& stats,
                               const ConfirmedStats::Stats& confirmed) noexcept {
    EffectBands bands;
    std::array<bool, caps::EffectCount> isDecided{};
    for (std::size_t index = 0u; index < caps::EffectSources.size() && index < curves.size(); ++index) {
        const caps::EffectSource& source = caps::EffectSources[index];
        const auto stat = static_cast<std::size_t>(source.stat);
        const auto effect = static_cast<std::size_t>(source.effect);
        const std::int32_t value = stats.pending[stat];
        if (isDecided[effect] || value <= confirmed[stat] || value <= 0 || value > stats.statLimit) {
            continue;
        }
        const caps::CapBand band = curves[index].bandAt(static_cast<std::size_t>(value));
        isDecided[effect] = stats.selectedStat == static_cast<std::int32_t>(stat);
        // The bands are declared from best to worst.
        bands[effect] = isDecided[effect] || !bands[effect] ? band : std::max(*bands[effect], band);
    }
    return bands;
}

NumberColors::NumberColors(const diagnostic::MemoryReader& memoryReader,
                           const TextColorWriter& colorWriter,
                           std::uintptr_t gameImageBase,
                           Log logWriter)
    : memory(memoryReader), writer(colorWriter), imageBase(gameImageBase), log(std::move(logWriter)) {}

void NumberColors::update(std::uintptr_t menuLayout,
                          const EffectTints& tints,
                          const std::array<bool, caps::EffectCount>& capped) {
    const bool hasTints = std::any_of(tints.begin(), tints.end(), [](const auto& tint) { return tint.has_value(); });
    if ((!hasTints && changes.empty()) || !preparePanel(menuLayout)) {
        return;
    }
    for (std::size_t index = 0u; index < caps::EffectCount; ++index) {
        const auto effect = static_cast<caps::Effect>(index);
        std::array<diagnostic::TextState, Column::ColumnCount> states;
        for (std::size_t column = 0u; column < states.size(); ++column) {
            const auto state = panel->read(memory, effect, static_cast<Column>(column));
            if (!state) {
                panel.reset();
                panelLayout.reset();
                report("numbers: the texts changed, searching again");
                return;
            }
            states[column] = *state;
        }
        const bool hasIncrease = states[Column::New].isVisible;
        const std::optional<std::uint32_t> none;
        apply(effect, Column::Current, states[Column::Current], !hasIncrease && capped[index] ? tints[index] : none);
        apply(effect, Column::New, states[Column::New], hasIncrease ? tints[index] : none);
        apply(effect, Column::Increase, states[Column::Increase], hasIncrease ? tints[index] : none);
    }
}

void NumberColors::reset() noexcept {
    panel.reset();
    panelLayout.reset();
}

bool NumberColors::preparePanel(std::uintptr_t menuLayout) {
    if (panelLayout != menuLayout) {
        panel.reset();
        panelLayout = menuLayout;
        attemptsLeft = SearchAttempts;
        framesUntilRetry = 0;
    }
    if (panel) {
        return true;
    }
    if (attemptsLeft == 0 || framesUntilRetry-- > 0) {
        return false;
    }
    --attemptsLeft;
    framesUntilRetry = SearchRetryFrames;
    panel = diagnostic::PanelTexts::find(memory, imageBase, menuLayout);
    if (!panel) {
        report("numbers: texts not recognised, left as they are");
        return false;
    }
    forgetLostTexts();
    const auto sample = panel->read(memory, caps::Effect::Life, Column::New);
    report(sample && sample->isDrawnDirectly ? "numbers: texts found, drawn directly"
                                             : "numbers: texts found, drawn from an image");
    return true;
}

// Keeps only the colours that are still in place after the menu was reopened.
void NumberColors::forgetLostTexts() {
    std::map<std::uintptr_t, Change> kept;
    for (std::size_t index = 0u; index < caps::EffectCount * Column::ColumnCount; ++index) {
        const auto effect = static_cast<caps::Effect>(index / Column::ColumnCount);
        const auto column = static_cast<Column>(index % Column::ColumnCount);
        const auto change = changes.find(panel->colorAddress(effect, column));
        const auto state = panel->read(memory, effect, column);
        if (change != changes.end() && state && state->color == change->second.written) {
            kept.insert(*change);
        }
    }
    changes = std::move(kept);
}

void NumberColors::apply(caps::Effect effect,
                         Column column,
                         const diagnostic::TextState& state,
                         std::optional<std::uint32_t> tint) {
    const std::uintptr_t address = panel->colorAddress(effect, column);
    const auto change = changes.find(address);
    const bool isOurs = change != changes.end() && change->second.written == state.color;
    if (change != changes.end() && !isOurs) {
        report("numbers: the game changed a coloured text");
    }
    const diagnostic::TextColor original = isOurs ? change->second.original : state.color;
    const diagnostic::TextColor wanted = tint ? tinted(original, *tint) : original;
    if (wanted != state.color && !writer.write(address, wanted)) {
        report("numbers: ERROR, a colour could not be written");
        return;
    }
    if (wanted == original) {
        changes.erase(address);
    } else {
        changes[address] = {original, wanted};
    }
}

void NumberColors::report(const std::string& message) {
    if (!reported[message]) {
        reported[message] = true;
        log(message);
    }
}

} // namespace nioh::statcaps::overlay
