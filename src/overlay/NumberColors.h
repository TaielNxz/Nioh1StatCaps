#pragma once

#include "caps/CapCurve.h"
#include "caps/EffectCatalog.h"
#include "diagnostic/LevelUpCapture.h"
#include "diagnostic/PanelTexts.h"
#include "overlay/ConfirmedStats.h"

#include <array>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace nioh::statcaps::overlay {

// Changes the colour of a text. With ColumnWriter, the only things that the mod may
// change in the game's memory.
class TextColorWriter {
public:
    virtual ~TextColorWriter() = default;

    virtual bool write(std::uintptr_t address, const diagnostic::TextColor& color) const noexcept = 0;
};

using EffectBands = std::array<std::optional<caps::CapBand>, caps::EffectCount>;

// Band of each effect that a raised stat feeds. If several do, the selected stat
// decides. If it is not one of them, the worst band does.
EffectBands bandsOfRaisedStats(const std::vector<caps::CapCurve>& curves,
                               const diagnostic::MenuStats& stats,
                               const ConfirmedStats::Stats& confirmed) noexcept;

// Colours the panel's numbers and gives them back the colour they had. It only
// writes to texts that it has just recognised, and only when the colour differs.
class NumberColors {
public:
    using Log = std::function<void(const std::string&)>;
    using EffectTints = std::array<std::optional<std::uint32_t>, caps::EffectCount>;

    NumberColors(const diagnostic::MemoryReader& memoryReader,
                 const TextColorWriter& colorWriter,
                 std::uintptr_t gameImageBase,
                 Log logWriter);

    // An effect without a tint keeps the game's colours. cappedEffects are those
    // that no longer grow: they show it even if there is no new value to colour.
    void update(std::uintptr_t menuLayout, const EffectTints& tints, const std::array<bool, caps::EffectCount>& capped);

    // For when the menu is not open: its texts may be gone, so nothing is written.
    // Colours still in place are given back if the same texts return.
    void reset() noexcept;

private:
    struct Change {
        diagnostic::TextColor original{};
        diagnostic::TextColor written{};
    };

    bool preparePanel(std::uintptr_t menuLayout);
    void forgetLostTexts();
    void apply(caps::Effect effect,
               diagnostic::PanelTexts::Column column,
               const diagnostic::TextState& state,
               std::optional<std::uint32_t> tint);
    void report(const std::string& message);

    const diagnostic::MemoryReader& memory;
    const TextColorWriter& writer;
    std::uintptr_t imageBase;
    Log log;

    std::optional<diagnostic::PanelTexts> panel;
    std::optional<std::uintptr_t> panelLayout;
    int attemptsLeft = 0;
    int framesUntilRetry = 0;
    std::map<std::uintptr_t, Change> changes;
    std::map<std::string, bool> reported;
};

} // namespace nioh::statcaps::overlay
