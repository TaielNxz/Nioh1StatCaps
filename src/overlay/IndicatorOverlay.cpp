#include "overlay/IndicatorOverlay.h"

#include "overlay/IconRaster.h"
#include "overlay/IndicatorLayout.h"

#include <array>
#include <exception>
#include <utility>

namespace nioh::statcaps::overlay {

namespace {

constexpr int RetryFrames = 60;
constexpr int MaxReports = 200;

} // namespace

IndicatorOverlay::IndicatorOverlay(const NiohUiFrameworkApiV1& frameworkApi,
                                   const diagnostic::MemoryReader& memoryReader,
                                   const TextColorWriter& colorWriter,
                                   std::uintptr_t gameImageBase,
                                   Log logWriter,
                                   SettingsLoader settingsLoader,
                                   Clock clockSource)
    : api(frameworkApi),
      memory(memoryReader),
      imageBase(gameImageBase),
      log(std::move(logWriter)),
      loadSettings(std::move(settingsLoader)),
      clock(std::move(clockSource)),
      numberColors(memoryReader, colorWriter, gameImageBase, log) {}

bool IndicatorOverlay::registerSurface() {
    NiohUiSurfaceDescV1 surface{};
    surface.struct_size = sizeof(surface);
    surface.id = "nioh1statcaps.indicators";
    surface.layer = NIOH_UI_LAYER_HUD;
    surface.flags = NIOH_UI_SURFACE_HUD_PASSIVE | NIOH_UI_SURFACE_HIDE_ON_LOADING_OR_VIDEO;
    surface.initially_visible = 1u;
    surface.on_render = &IndicatorOverlay::onRender;
    surface.user_data = this;
    NiohUiSurfaceHandle handle = 0u;
    return api.register_surface(&surface, &handle) != 0u;
}

void __cdecl IndicatorOverlay::onRender(NiohUiDrawContext* context,
                                        const NiohUiGameContext* game,
                                        void* self) noexcept {
    auto* overlay = static_cast<IndicatorOverlay*>(self);
    if (context == nullptr || game == nullptr || overlay == nullptr || overlay->hasFailed) {
        return;
    }
    // Nothing may escape into the framework. After an error the icons stay off.
    try {
        overlay->render(context, *game);
    } catch (const std::exception& error) {
        overlay->hasFailed = true;
        try {
            overlay->reportState(std::string("STOPPED: ") + error.what());
        } catch (...) {
        }
    } catch (...) {
        overlay->hasFailed = true;
    }
}

void IndicatorOverlay::render(NiohUiDrawContext* context, const NiohUiGameContext& game) {
    std::uint32_t width = 0u;
    std::uint32_t height = 0u;
    api.draw_get_viewport(context, &width, &height);
    if (width == 0u || height == 0u) {
        return;
    }
    if (framesUntilRetry > 0) {
        --framesUntilRetry;
        return;
    }
    // Done before the menu opens, so that opening it does not cause a hitch.
    if (!prepareIcons(IndicatorLayout(width, height, settings.placement).iconSize())) {
        framesUntilRetry = RetryFrames;
        return;
    }

    diagnostic::MenuStats stats;
    const diagnostic::CaptureStatus status = diagnostic::captureMenuStats(memory, imageBase, stats);
    if (status != diagnostic::CaptureStatus::Ok) {
        curves.clear();
        confirmedStats.reset();
        dimmer.reset();
        numberColors.reset();
        reportState(std::string("waiting: ") + diagnostic::describe(status));
        return;
    }
    confirmedStats.update(stats.confirmed);
    if (curves.empty()) {
        settings = loadSettings();
        // Only a new size in the file makes this create them again.
        if (!prepareIcons(IndicatorLayout(width, height, settings.placement).iconSize())) {
            framesUntilRetry = RetryFrames;
            return;
        }
    }
    if (!prepareCurves(static_cast<std::size_t>(stats.statLimit))) {
        framesUntilRetry = RetryFrames;
        return;
    }
    updateNumbers(stats);
    if (!settings.isEnabled || !settings.hasIcons) {
        reportState(settings.isEnabled ? "hidden: icons off in the settings" : "hidden: mod off in the settings");
        return;
    }
    if (game.is_common_window_open != 0u || game.is_pause_menu_open != 0u) {
        reportState(game.is_common_window_open != 0u ? "hidden: game dialog open" : "hidden: pause menu open");
        return;
    }
    const bool isHelpShown = diagnostic::helpPhase(memory, imageBase) == diagnostic::WindowPhase::Shown;
    const diagnostic::WindowPhase confirm = diagnostic::confirmPhase(memory, imageBase);
    const bool isConfirmShown = confirm == diagnostic::WindowPhase::Shown;
    dimmer.update(isHelpShown || isConfirmShown, clock());
    drawIndicators(context, stats, confirm != diagnostic::WindowPhase::Closed);
    reportState("DRAWING: viewport " + std::to_string(width) + "x" + std::to_string(height) + ", stat limit " +
                std::to_string(stats.statLimit) + (isHelpShown ? ", dimmed by the help" : isConfirmShown ? ", behind the confirmation" : ""));
}

bool IndicatorOverlay::prepareIcons(std::uint32_t iconSize) {
    // The framework drops every texture if it loses the graphics device.
    NiohUiTextureInfoV1 info{};
    info.struct_size = sizeof(info);
    if (iconSize == currentIconSize && !effectIcons.empty() &&
        api.get_texture_info(effectIcons.back().texture, &info) != 0u) {
        return true;
    }
    if ((api.get_capabilities() & NIOH_UI_CAP_RENDER_READY) == 0u) {
        return false;
    }
    releaseIcons();
    if (!createIcons(iconSize)) {
        releaseIcons();
        reportState("ERROR: icons could not be created");
        return false;
    }
    currentIconSize = iconSize;
    return true;
}

bool IndicatorOverlay::createIcons(std::uint32_t iconSize) {
    const auto createIcon = [this](const IconImage& image) {
        return Icon{api.create_texture_rgba(image.width, image.height, image.rgba.data()), image.width, image.padding};
    };
    for (std::size_t effect = 0u; effect < caps::EffectCount; ++effect) {
        effectIcons.push_back(createIcon(rasterizeEffect(static_cast<caps::Effect>(effect), iconSize)));
        if (effectIcons.back().texture == 0u) {
            return false;
        }
    }
    return true;
}

void IndicatorOverlay::releaseIcons() noexcept {
    for (const Icon& icon : effectIcons) {
        api.release_texture(icon.texture);
    }
    effectIcons.clear();
    currentIconSize = 0u;
}

// The table and the settings are read again each time the menu opens.
bool IndicatorOverlay::prepareCurves(std::size_t statLimit) {
    if (!curves.empty() && curvesLimit == statLimit) {
        return true;
    }
    curves.clear();
    std::vector<std::uint8_t> table;
    const diagnostic::CaptureStatus status = diagnostic::captureTable(memory, imageBase, table);
    if (status != diagnostic::CaptureStatus::Ok) {
        reportState(std::string("ERROR: ") + diagnostic::describe(status));
        return false;
    }
    for (const caps::EffectSource& source : caps::EffectSources) {
        curves.push_back(caps::makeCurve(table, source, statLimit));
    }
    curvesLimit = statLimit;
    return true;
}

void IndicatorOverlay::updateNumbers(const diagnostic::MenuStats& stats) {
    NumberColors::EffectTints tints;
    std::array<bool, caps::EffectCount> capped{};
    if (settings.isEnabled && settings.hasNumberColors) {
        const EffectBands bands = bandsOfRaisedStats(curves, stats, confirmedStats.values());
        for (std::size_t effect = 0u; effect < bands.size(); ++effect) {
            if (bands[effect] && settings.isShown(static_cast<caps::Effect>(effect))) {
                tints[effect] = settings.numberTintFor(*bands[effect]);
                capped[effect] = settings.marksCappedValue && *bands[effect] == caps::CapBand::Capped;
            }
        }
    }
    numberColors.update(stats.menuLayout, tints, capped);
}

void IndicatorOverlay::drawIndicators(NiohUiDrawContext* context,
                                      const diagnostic::MenuStats& stats,
                                      bool isConfirmVisible) {
    std::uint32_t width = 0u;
    std::uint32_t height = 0u;
    api.draw_get_viewport(context, &width, &height);
    const IndicatorLayout layout(width, height, settings.placement);

    std::array<std::size_t, game::StatCount> drawnEffects{};
    for (std::size_t index = 0u; index < caps::EffectSources.size(); ++index) {
        const caps::EffectSource& source = caps::EffectSources[index];
        if (!settings.isShown(source.effect)) {
            continue; // The next icons of the row take its place
        }
        const auto stat = static_cast<std::size_t>(source.stat);
        const std::size_t column = drawnEffects[stat]++;
        const PixelPosition position = layout.iconPosition(stat, column);
        const std::int32_t value = stats.pending[stat];
        const bool isCovered = isConfirmVisible && layout.isBehindConfirm(stat, column);
        if (isCovered || value <= 0 || value > stats.statLimit) {
            continue;
        }
        const caps::CapBand band = curves[index].bandAt(static_cast<std::size_t>(value));
        drawIcon(context, effectIcons[static_cast<std::size_t>(source.effect)], position.x, position.y,
                 dimmer.apply(settings.tintFor(band, value > confirmedStats.values()[stat])));
    }
}

void IndicatorOverlay::drawIcon(NiohUiDrawContext* context, const Icon& icon, int x, int y, std::uint32_t tint) const {
    const int padding = static_cast<int>(icon.padding);
    const float side = static_cast<float>(icon.size);
    api.draw_image(context, icon.texture, static_cast<float>(x - padding), static_cast<float>(y - padding), side, side,
                   tint);
}

void IndicatorOverlay::reportState(const std::string& state) {
    if (state == lastState || reportCount >= MaxReports) {
        return;
    }
    lastState = state;
    ++reportCount;
    log(state);
}

} // namespace nioh::statcaps::overlay
