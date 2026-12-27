#pragma once

#include "Nioh1UiFrameworkApi.h"
#include "caps/CapCurve.h"
#include "caps/EffectCatalog.h"
#include "diagnostic/LevelUpCapture.h"
#include "diagnostic/MemoryReader.h"
#include "overlay/ColumnSpacer.h"
#include "overlay/ConfirmedStats.h"
#include "overlay/MenuDimmer.h"
#include "overlay/IconSettings.h"
#include "overlay/IndicatorLayout.h"
#include "overlay/NumberColors.h"

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace nioh::statcaps::overlay {

// Draws the cap icons while the level-up menu is open, makes room for them and
// colours the panel's numbers.
// The framework calls it on the render thread. The object, the API table and the
// log must outlive the registered surface, which is never removed.
class IndicatorOverlay {
public:
    using Log = std::function<void(const std::string&)>;
    using SettingsLoader = std::function<IconSettings()>;
    using Clock = std::function<MenuDimmer::TimePoint()>;

    IndicatorOverlay(const NiohUiFrameworkApiV1& frameworkApi,
                     const diagnostic::MemoryReader& memoryReader,
                     const TextColorWriter& colorWriter,
                     const ColumnWriter& columnWriter,
                     std::uintptr_t gameImageBase,
                     Log logWriter,
                     SettingsLoader settingsLoader,
                     Clock clockSource = std::chrono::steady_clock::now);

    IndicatorOverlay(const IndicatorOverlay&) = delete;
    IndicatorOverlay& operator=(const IndicatorOverlay&) = delete;

    bool registerSurface();

private:
    struct Icon {
        NiohUiTextureHandle texture = 0u;
        std::uint32_t size = 0u;
        std::uint32_t padding = 0u;
    };

    static void __cdecl onRender(NiohUiDrawContext* context, const NiohUiGameContext* game, void* self) noexcept;

    void render(NiohUiDrawContext* context, const NiohUiGameContext& game);
    IndicatorLayout layoutFor(std::uint32_t width, std::uint32_t height) const noexcept;
    void updateMenu();
    bool prepareIcons(const IndicatorLayout& layout);
    bool createIcons(std::uint32_t iconSize, std::uint32_t valueSize);
    void releaseIcons() noexcept;
    bool prepareCurves(std::size_t statLimit);
    void updateNumbers(const diagnostic::MenuStats& stats);
    void drawIndicators(NiohUiDrawContext* context, const IndicatorLayout& layout, const diagnostic::MenuStats& stats, bool isConfirmVisible);
    void drawValue(NiohUiDrawContext* context, const std::string& value, PixelPosition square, std::uint32_t tint) const;
    void drawIcon(NiohUiDrawContext* context, const Icon& icon, int x, int y, std::uint32_t tint) const;
    void reportState(const std::string& state);

    const NiohUiFrameworkApiV1& api;
    const diagnostic::MemoryReader& memory;
    std::uintptr_t imageBase;
    Log log;
    SettingsLoader loadSettings;
    Clock clock;

    std::vector<Icon> effectIcons;
    std::vector<Icon> glyphIcons; // In the order of ValueGlyphs
    std::uint32_t currentIconSize = 0u;
    std::uint32_t currentValueSize = 0u;
    std::vector<caps::CapCurve> curves;
    std::size_t curvesLimit = 0u;
    IconSettings settings;
    ConfirmedStats confirmedStats;
    MenuDimmer dimmer;
    NumberColors numberColors;
    ColumnSpacer columnSpacer;
    bool areColumnsSpread = true; // Expected, until the menu opens
    bool areSettingsCurrent = false;
    int framesUntilRetry = 0;
    std::string lastState;
    int reportCount = 0;
    bool hasFailed = false;
};

} // namespace nioh::statcaps::overlay
