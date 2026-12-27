#include "FakeFramework.h"
#include "FakeGame.h"
#include "FakePanel.h"
#include "TestSupport.h"
#include "overlay/IconRaster.h"
#include "overlay/IconSettings.h"
#include "overlay/IndicatorLayout.h"
#include "overlay/IndicatorOverlay.h"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <map>
#include <memory>
#include <set>
#include <sstream>
#include <string_view>

namespace {

using namespace nioh::statcaps;
using namespace nioh::statcaps::overlay;
using namespace nioh::statcaps::test::fake;
using test::FakeFramework;
using test::FakeMemory;
using test::require;

constexpr std::string_view Glyphs = "0123456789.";
constexpr std::size_t IconTextureCount = caps::EffectCount + Glyphs.size();
const IconSettings Defaults;
std::filesystem::path shippedSettings;

struct Scene {
    FakeMemory memory = makeGame();
    FakeFramework framework;
    std::vector<std::string> log;
    std::vector<std::string> numberLog;
    std::vector<std::string> columnLog;
    IconSettings settings;
    int settingsLoads = 0;
    MenuDimmer::TimePoint now{std::chrono::hours(1)};
    FakeColorWriter writer{memory};
    FakeColumnWriter columnWriter{memory};
    IndicatorOverlay overlay{framework.api, memory, writer, columnWriter, ImageBase,
                             [this](const std::string& line) {
                                 (line.rfind("numbers:", 0u) == 0u   ? numberLog
                                  : line.rfind("columns:", 0u) == 0u ? columnLog
                                                                     : log)
                                     .push_back(line);
                             },
                             [this] {
                                 ++settingsLoads;
                                 return settings;
                             },
                             [this] { return now; }};

    Scene() { require(overlay.registerSurface(), "Registration failed"); }

    // Invented curve: grows by 4 up to 20, by 2 up to 40, by 0 from there.
    void writeCurve(std::size_t column) {
        std::uint16_t value = 0u;
        for (std::size_t row = 0u; row < 1000u; ++row) {
            memory.write(Table + column + 88u * row, value);
            value = static_cast<std::uint16_t>(value + (row < 20u ? 4 : row < 40u ? 2 : 0));
        }
    }

    void setConfirmed(std::size_t stat, std::int32_t value) { memory.write(SaveData + 0xAE5C8u + 4u * stat, value); }

    std::uint32_t firstTint() {
        framework.renderFrame();
        return framework.draws.front().tint;
    }

    void setPending(std::size_t stat, std::int32_t value) { memory.write(Menu + 0x74u + 4u * stat, value); }
};

void registersAPassiveSurface() {
    const Scene scene;
    const std::uint32_t flags = scene.framework.surface.flags;
    require((flags & NIOH_UI_SURFACE_HUD_PASSIVE) != 0u, "The surface must be passive");
    constexpr std::uint32_t Intrusive = NIOH_UI_SURFACE_INTERACTIVE_MODAL | NIOH_UI_SURFACE_CAPTURE_KEYBOARD |
                                        NIOH_UI_SURFACE_CAPTURE_MOUSE | NIOH_UI_SURFACE_CAPTURE_GAMEPAD |
                                        NIOH_UI_SURFACE_REQUEST_WORLD_PAUSE | NIOH_UI_SURFACE_SHOW_CURSOR;
    require((flags & Intrusive) == 0u, "The surface must not capture input or pause the game");
}

void drawsOneIconPerEffect() {
    Scene scene;
    scene.framework.renderFrame();
    require(scene.framework.draws.size() == caps::EffectSources.size(), "Expected one icon per effect");
    std::set<std::pair<float, float>> positions;
    for (const FakeFramework::Draw& draw : scene.framework.draws) {
        positions.insert({draw.x, draw.y});
        const FakeFramework::Texture& texture = scene.framework.textures.at(draw.texture);
        require(draw.width == static_cast<float>(texture.width) && draw.height == static_cast<float>(texture.height),
                "Icons must not be stretched");
        require(draw.x == std::floor(draw.x) && draw.y == std::floor(draw.y), "Icons must sit on whole pixels");
    }
    require(positions.size() == caps::EffectSources.size(), "Two icons overlap");
}

void colorsFollowThePendingValue() {
    Scene scene;
    scene.writeCurve(0x18u);
    const auto firstTint = [&](std::int32_t value) {
        scene.setPending(0u, value);
        scene.framework.renderFrame();
        return scene.framework.draws.front().tint;
    };
    require(firstTint(19) == Defaults.fullTint, "Expected green at 19");
    require(firstTint(20) == Defaults.reducedTint, "Expected yellow at 20");
    require(firstTint(40) == Defaults.cappedTint, "Expected red at 40");
    require(scene.framework.draws.size() == caps::EffectSources.size(), "A capped effect only changes colour");
}

void staysNeutralUntilRaised() {
    Scene scene;
    scene.writeCurve(0x18u);
    scene.setConfirmed(0u, 40);
    scene.setPending(0u, 40);
    require(scene.firstTint() == Defaults.idleTint, "An unraised stat must be neutral, even if capped");
    scene.setPending(0u, 41);
    require(scene.firstTint() == Defaults.cappedTint, "A raised stat must take its colour");
    int colored = 0;
    for (const FakeFramework::Draw& draw : scene.framework.draws) {
        colored += draw.tint != Defaults.idleTint ? 1 : 0;
    }
    require(colored == 4, "Only Body and the already raised Magic may have colour");
    scene.setPending(0u, 40);
    require(scene.firstTint() == Defaults.idleTint, "Taking the points back must restore the neutral tone");
}

void ignoresTheGamePreview() {
    Scene scene;
    scene.setPending(0u, 15);
    const std::uint32_t raised = scene.firstTint();
    require(raised != Defaults.idleTint, "Expected a raised stat");
    for (int preview = 0; preview < 20; ++preview) {
        scene.setConfirmed(0u, 15);
        require(scene.firstTint() == raised && scene.firstTint() == raised, "The preview must not cause a flicker");
        scene.setConfirmed(0u, 10);
        require(scene.firstTint() == raised, "The preview must not cause a flicker");
    }
    scene.setConfirmed(0u, 15);
    for (int frame = 0; frame < 10; ++frame) {
        scene.framework.renderFrame();
    }
    require(scene.firstTint() == Defaults.idleTint, "Confirmed points must become neutral");
}

void appliesTheSettings() {
    Scene scene;
    scene.settings.idleTint = packColor(1u, 2u, 3u);
    require(scene.firstTint() == packColor(1u, 2u, 3u), "The neutral colour was not applied");
    scene.settings.colorMode = ColorMode::Always;
    scene.settings.fullTint = scene.settings.reducedTint = packColor(4u, 5u, 6u);
    require(scene.firstTint() == packColor(1u, 2u, 3u) && scene.settingsLoads == 1, "Read once per opening");
    scene.memory.write(Menu + 0x60u, std::int32_t{0});
    scene.framework.renderFrame();
    scene.memory.write(Menu + 0x60u, std::int32_t{3});
    require(scene.firstTint() == packColor(4u, 5u, 6u) && scene.settingsLoads == 2, "Reopening must read them again");
}

void colorsThePanelNumbers() {
    Scene scene;
    addPanel(scene.memory);
    scene.writeCurve(0x18u);
    scene.setConfirmed(0u, 10);
    scene.setPending(0u, 40);
    setVisible(scene.memory, 0x6Bu, true);
    setVisible(scene.memory, 0x81u, true);
    scene.framework.renderFrame();
    require(colorOf(scene.memory, 0x6Bu) == Defaults.numberCappedTint &&
                colorOf(scene.memory, 0x81u) == Defaults.numberCappedTint && colorOf(scene.memory, 0x55u) == White,
            "Expected a red new value and increase");
    require(scene.numberLog.size() == 1u && scene.numberLog[0] == "numbers: texts found, drawn directly", "Wrong log");
    scene.setPending(0u, 10);
    scene.framework.renderFrame();
    require(colorOf(scene.memory, 0x6Bu) == White && colorOf(scene.memory, 0x81u) == Blue,
            "Taking the points back must restore the game's colours");
}

void makesRoomForTheIcons() {
    Scene scene;
    addPanel(scene.memory);
    addColumns(scene.memory);
    const auto frame = [&] {
        scene.framework.renderFrame();
        applyMoves(scene.memory);
    };
    const auto iconLeft = [&](std::size_t index) {
        const FakeFramework::Draw& draw = scene.framework.draws.at(index);
        const float size = scene.framework.textures.at(draw.texture).width == rasterizeEffect(caps::Effect::Life, 20u).width ? 20.0f : 16.0f;
        return draw.x + (draw.width - size) / 2.0f;
    };
    scene.memory.write(Menu + 0x60u, std::int32_t{0});
    frame();
    require(columnPositions(scene.memory) == GameColumns, "A closed menu must not change");
    const int created = scene.framework.texturesCreated;
    scene.memory.write(Menu + 0x60u, std::int32_t{2});
    frame();
    require(columnPositions(scene.memory) == SpreadColumns && scene.framework.draws.empty(),
            "The columns must move while the menu opens");
    scene.memory.write(Menu + 0x60u, std::int32_t{3});
    frame();
    require(scene.settingsLoads == 1 && scene.framework.texturesCreated == created, "Opening must not cause a hitch");
    require(iconLeft(0u) == 773.0f && iconLeft(2u) == 773.0f && iconLeft(3u) == 805.0f, "Wrong icons");

    scene.settings.hasSpreadColumns = false;
    scene.memory.write(Menu + 0x60u, std::int32_t{8});
    frame();
    scene.memory.write(Menu + 0x60u, std::int32_t{2});
    frame();
    scene.memory.write(Menu + 0x60u, std::int32_t{3});
    frame();
    require(columnPositions(scene.memory) == GameColumns, "Off must put the columns back");
    require(iconLeft(0u) == 814.0f && iconLeft(3u) == 850.0f, "Off must bring back the previous icons");
}

void spreadsOnlyForTheIcons() {
    for (bool IconSettings::*const part : {&IconSettings::isEnabled, &IconSettings::hasIcons, &IconSettings::hasSpreadColumns}) {
        Scene scene;
        addPanel(scene.memory);
        addColumns(scene.memory);
        scene.settings.*part = false;
        scene.framework.renderFrame();
        require(scene.columnWriter.moves == 0 && scene.columnWriter.requests == 0, "Nothing may be written");
    }
}

void leavesTheNumbersAloneWhenOff() {
    Scene scene;
    addPanel(scene.memory);
    scene.settings.hasNumberColors = false;
    scene.framework.renderFrame();
    require(scene.writer.writes == 0 && scene.numberLog.empty() && !scene.framework.draws.empty(),
            "Off must only affect the numbers");
}

void drawsIconsWithoutThePanel() {
    Scene scene;
    for (int frame = 0; frame < 300; ++frame) {
        scene.framework.renderFrame();
    }
    require(scene.writer.writes == 0 && scene.framework.draws.size() == caps::EffectSources.size(),
            "The icons must not depend on the panel");
    require(scene.numberLog.size() == 1u, "An unknown panel must be reported once");
}

void turnsEachPartOff() {
    // Magic is raised far beyond the last growth, so its row says "capped".
    const auto run = [](const auto& change) {
        auto scene = std::make_unique<Scene>();
        addPanel(scene->memory);
        for (const std::size_t column : {0x4Cu, 0x4Eu, 0x54u}) {
            scene->writeCurve(column);
        }
        scene->setPending(6u, 50);
        setVisible(scene->memory, 0x79u, true); // Onmyo power grows, onmyo capacity does not
        setVisible(scene->memory, 0x8Fu, true);
        change(scene->settings);
        scene->framework.renderFrame();
        return scene;
    };
    const auto countColored = [](const Scene& scene) {
        const auto& draws = scene.framework.draws;
        return std::count_if(draws.begin(), draws.end(), [](const auto& draw) { return draw.tint != Defaults.idleTint; });
    };
    const auto isRed = [](const Scene& scene, std::uint32_t component) {
        return colorOf(scene.memory, component) == Defaults.numberCappedTint;
    };

    const auto all = run([](IconSettings&) {});
    require(countColored(*all) == 3 && isRed(*all, 0x79u) && isRed(*all, 0x8Fu) && isRed(*all, 0x64u), "Wrong scene");

    const auto disabled = run([](IconSettings& settings) { settings.isEnabled = false; });
    require(disabled->framework.draws.empty() && disabled->writer.writes == 0, "Off must hide everything");
    require(disabled->log.back() == "hidden: mod off in the settings", "Wrong log");

    const auto noIcons = run([](IconSettings& settings) { settings.hasIcons = false; });
    require(noIcons->framework.draws.empty() && isRed(*noIcons, 0x79u), "Only the icons must disappear");

    const auto noIconColors = run([](IconSettings& settings) {
        settings.hasIconColors = false;
        settings.colorMode = ColorMode::Always;
    });
    require(noIconColors->framework.draws.size() == caps::EffectSources.size() && countColored(*noIconColors) == 0 &&
                isRed(*noIconColors, 0x79u),
            "Only the icons must lose their colour");

    const auto noCapped = run([](IconSettings& settings) { settings.marksCappedValue = false; });
    require(!isRed(*noCapped, 0x64u) && isRed(*noCapped, 0x79u) && countColored(*noCapped) == 3,
            "Only the value that does not grow must stay white");

    const auto noPower = run([](IconSettings& settings) {
        settings.hiddenEffects[static_cast<std::size_t>(caps::Effect::OnmyoPower)] = true;
    });
    require(noPower->framework.draws.size() == caps::EffectSources.size() - 2u && !isRed(*noPower, 0x79u) &&
                isRed(*noPower, 0x64u),
            "One effect must disappear from both stats and from the panel");
    const auto isMagicRow = [](const auto& draw) { return draw.tint != Defaults.idleTint; };
    const auto firstOf = [&](const Scene& scene) {
        return std::find_if(scene.framework.draws.begin(), scene.framework.draws.end(), isMagicRow)->x;
    };
    require(firstOf(*noPower) == firstOf(*all), "The remaining icons must close the gap");
}

// The values under the icons, by row and from left to right.
std::vector<std::string> shownValues(const Scene& scene) {
    std::map<NiohUiTextureHandle, char> glyphs;
    for (const auto& [handle, texture] : scene.framework.textures) {
        for (const char glyph : Glyphs) {
            if (texture.rgba == rasterizeGlyph(glyph, 16u).rgba) {
                glyphs[handle] = glyph;
            }
        }
    }
    std::vector<std::string> values;
    float previousX = 0.0f;
    float previousY = -1.0f;
    for (const FakeFramework::Draw& draw : scene.framework.draws) {
        const auto found = glyphs.find(draw.texture);
        if (found == glyphs.end()) {
            previousY = -1.0f;
            continue;
        }
        if (draw.y != previousY) {
            values.emplace_back();
        } else {
            require(draw.x > previousX, "The digits must go from left to right");
        }
        values.back() += found->second;
        previousX = draw.x;
        previousY = draw.y;
    }
    return values;
}

void showsWhatEachStatAddsToASharedEffect() {
    using Values = std::vector<std::string>;
    Scene scene;
    for (std::size_t stat = 0u; stat < 8u; ++stat) {
        scene.setConfirmed(stat, 10);
        scene.setPending(stat, 10);
    }
    for (const std::size_t column : {0x18u, 0x28u, 0x2Au, 0x30u, 0x4Cu, 0x4Eu, 0x54u, 0x56u, 0x58u, 0x5Au}) {
        scene.writeCurve(column);
    }
    const auto shown = [&] {
        scene.framework.renderFrame();
        return shownValues(scene);
    };
    require(shown().empty(), "Nothing is raised");
    scene.setPending(6u, 30); // Magic: 10 points of 4 and 10 of 2
    require(shown().empty(), "A single raised stat already has its increase in the panel");
    scene.setPending(7u, 11);
    require(shown() == Values{"60", "60", "4", "4"}, "Expected onmyo power and yokai realm of both stats");
    for (const FakeFramework::Draw& draw : scene.framework.draws) {
        require(draw.x == std::floor(draw.x) && draw.y == std::floor(draw.y), "Digits must sit on whole pixels");
    }
    scene.setPending(6u, 10);
    require(shown().empty(), "Taking the points back must remove the values");

    scene.setPending(7u, 10);
    scene.setPending(2u, 13);
    scene.setPending(3u, 11);
    require(shown() == Values{"1.2", "0.4"}, "The weight must have one decimal");
    scene.setConfirmed(3u, 50);
    scene.setPending(3u, 51);
    for (int frame = 0; frame < 10; ++frame) {
        scene.framework.renderFrame();
    }
    require(shown() == Values{"1.2", "0.0"}, "A stat that adds nothing must say so");
}

void hidesTheSharedValues() {
    const auto run = [](const auto& change) {
        auto scene = std::make_unique<Scene>();
        for (const std::size_t stat : {0u, 2u, 6u, 7u}) {
            scene->setConfirmed(stat, 10);
            scene->setPending(stat, 20);
        }
        for (const std::size_t column : {0x18u, 0x28u, 0x4Cu, 0x54u, 0x58u, 0x5Au}) {
            scene->writeCurve(column);
        }
        change(*scene);
        scene->framework.renderFrame();
        return scene;
    };
    const auto all = run([](Scene&) {});
    require(shownValues(*all).size() == 6u, "Expected life, onmyo power and yokai realm");

    const auto off = run([](Scene& scene) { scene.settings.hasSharedValues = false; });
    require(shownValues(*off).empty() && off->framework.draws.size() == caps::EffectSources.size(), "Only the values");

    const auto noLife = run([](Scene& scene) {
        scene.settings.hiddenEffects[static_cast<std::size_t>(caps::Effect::Life)] = true;
    });
    require(shownValues(*noLife).size() == 4u, "A hidden effect must not show its value");

    const auto confirming = run([](Scene& scene) { scene.memory.write(Confirm + 0x60u, std::int32_t{2}); });
    require(shownValues(*confirming).size() == 2u, "The values must stay behind the confirmation");

    const auto broken = run([](Scene& scene) { scene.setPending(2u, 100000); });
    require(shownValues(*broken).size() == 4u, "An impossible value must not count as raised");
}

void appliesTheSizeOnlyOnce() {
    Scene scene;
    scene.settings.placement = {150, 10, -4};
    scene.framework.renderFrame();
    const FakeFramework::Draw first = scene.framework.draws.front();
    const IconImage expected = rasterizeEffect(caps::Effect::Life, 24u);
    require(first.width == static_cast<float>(expected.width), "Expected icons of 24 pixels");
    require(first.x + static_cast<float>(expected.padding) == 824.0f &&
                first.y + static_cast<float>(expected.padding) == 157.0f,
            "Wrong position");
    const int created = scene.framework.texturesCreated;
    scene.memory.write(Menu + 0x60u, std::int32_t{0});
    scene.framework.renderFrame();
    scene.memory.write(Menu + 0x60u, std::int32_t{3});
    scene.framework.renderFrame();
    require(scene.framework.texturesCreated == created && scene.framework.textures.size() == IconTextureCount,
            "Reopening with the same size must reuse the icons");
}

void hidesOnlyWhatTheConfirmationCovers() {
    const IndicatorLayout base(1920u, 1080u);
    require(!base.isBehindConfirm(3u, 0u) && base.isBehindConfirm(4u, 0u) && base.isBehindConfirm(7u, 2u), "Default");
    const IndicatorLayout aside(1920u, 1080u, {100, -300, 0});
    require(!aside.isBehindConfirm(7u, 2u), "Icons beside the box are not covered");
    const IndicatorLayout lower(1920u, 1080u, {100, 0, 60});
    require(lower.isBehindConfirm(3u, 0u) && !lower.isBehindConfirm(1u, 0u), "Lowered icons may be covered");
    const IndicatorLayout below(1920u, 1080u, {100, 0, 400});
    require(!below.isBehindConfirm(7u, 0u), "Icons under the box are not covered");
    require(!base.isValueBehindConfirm(3u, 0u) && base.isValueBehindConfirm(4u, 0u), "Default values");
    const IndicatorLayout touching(1920u, 1080u, {100, 0, 25});
    require(!touching.isBehindConfirm(3u, 0u) && touching.isValueBehindConfirm(3u, 0u), "Only the value is covered");
}

LoadedSettings parse(const std::string& text) {
    std::istringstream input(text);
    return parseIconSettings(input);
}

bool areEqual(const IconSettings& a, const IconSettings& b) {
    return a.colorMode == b.colorMode && a.idleTint == b.idleTint && a.fullTint == b.fullTint &&
           a.reducedTint == b.reducedTint && a.minimalTint == b.minimalTint && a.cappedTint == b.cappedTint &&
           a.hasNumberColors == b.hasNumberColors && a.numberFullTint == b.numberFullTint &&
           a.numberReducedTint == b.numberReducedTint && a.numberMinimalTint == b.numberMinimalTint &&
           a.numberCappedTint == b.numberCappedTint && a.isEnabled == b.isEnabled && a.hasIcons == b.hasIcons &&
           a.hasIconColors == b.hasIconColors && a.hasSharedValues == b.hasSharedValues && a.marksCappedValue == b.marksCappedValue &&
           a.hasSpreadColumns == b.hasSpreadColumns &&
           a.hiddenEffects == b.hiddenEffects && a.placement == b.placement;
}

void parsesSettings() {
    const LoadedSettings loaded = parse("\xEF\xBB\xBF; note\r\n\r\n COLORMODE = always \r\nIdleColor=#010203\r\n"
                                        "FullColor=#0a0B0c\nReducedColor = #000001\nMinimalColor=#000002\nCappedColor=#000003\n"
                                        "NumberColors = Off\nNumberFullColor=#000004\nNumberReducedColor=#000005\n"
                                        "NumberMinimalColor=#000006\nNumberCappedColor=#000007");
    IconSettings expected;
    expected.colorMode = ColorMode::Always;
    expected.idleTint = 0xFF030201u;
    expected.fullTint = 0xFF0C0B0Au;
    expected.reducedTint = 0xFF010000u;
    expected.minimalTint = 0xFF020000u;
    expected.cappedTint = 0xFF030000u;
    expected.hasNumberColors = false;
    expected.numberFullTint = 0xFF040000u;
    expected.numberReducedTint = 0xFF050000u;
    expected.numberMinimalTint = 0xFF060000u;
    expected.numberCappedTint = 0xFF070000u;
    require(areEqual(loaded.settings, expected) && loaded.report == "settings: loaded", "Wrong settings");
}

void parsesTheVisibilityAndPlacement() {
    const LoadedSettings loaded = parse("Enabled=off\nIcons=off\nIconColors=off\nSharedValues=off\nSpreadColumns=off\nNumberCappedValue=off\n"
                                        "IconSize=50\nIconOffsetX=-2000\nIconOffsetY=+15\n");
    IconSettings expected;
    expected.isEnabled = expected.hasIcons = expected.hasIconColors = expected.hasSharedValues = expected.hasSpreadColumns = expected.marksCappedValue = false;
    expected.placement = {50, -2000, 15};
    require(areEqual(loaded.settings, expected) && loaded.report == "settings: loaded", "Wrong settings");

    const std::pair<const char*, caps::Effect> keys[]{{"ShowLife", caps::Effect::Life},
                                                      {"ShowKi", caps::Effect::Ki},
                                                      {"ShowEquipWeight", caps::Effect::EquipWeight},
                                                      {"ShowKiPulse", caps::Effect::KiPulse},
                                                      {"ShowNinjutsuPower", caps::Effect::NinjutsuPower},
                                                      {"ShowNinjutsuCapacity", caps::Effect::NinjutsuCapacity},
                                                      {"ShowOnmyoPower", caps::Effect::OnmyoPower},
                                                      {"ShowOnmyoCapacity", caps::Effect::OnmyoCapacity},
                                                      {"ShowGuardianSpiritBond", caps::Effect::GuardianSpiritBond},
                                                      {"ShowYokaiRealmResistance", caps::Effect::YokaiRealmResistance}};
    for (const auto& [key, effect] : keys) {
        IconSettings hidden;
        hidden.hiddenEffects[static_cast<std::size_t>(effect)] = true;
        require(areEqual(parse(std::string(key) + " = Off").settings, hidden), std::string("Wrong effect for ") + key);
    }
    for (const char* line : {"IconSize=49", "IconSize=201", "IconSize=", "IconSize=-", "IconSize=1e2", "IconSize=99999",
                             "IconOffsetX=2001", "IconOffsetX=--5", "IconOffsetY=5px", "ShowKi=no", "Enabled=1"}) {
        const LoadedSettings invalid = parse(line);
        require(areEqual(invalid.settings, Defaults) && invalid.report != "settings: loaded", std::string("Accepted ") + line);
    }
}

void keepsDefaultsForInvalidLines() {
    const LoadedSettings loaded = parse("IdleColor = #12345\nFullColor = red\nReducedColor = #GG0000\nColorMode = 1\n"
                                        "Unknown = #000000\nCappedColor\nMinimalColor =\n=\nIdleColor = #+12345\n"
                                        "NumberColors = yes\n");
    require(areEqual(loaded.settings, Defaults), "Invalid lines must keep the defaults");
    require(loaded.report == "settings: 10 line(s) ignored, first at line 1", "Wrong report: " + loaded.report);
}

void shipsTheDefaults() {
    const LoadedSettings shipped = loadIconSettings(shippedSettings);
    require(areEqual(shipped.settings, Defaults) && shipped.report == "settings: loaded",
            "The shipped file must match the defaults");
    const LoadedSettings missing = loadIconSettings(shippedSettings.parent_path() / "missing.ini");
    require(areEqual(missing.settings, Defaults) && missing.report != shipped.report, "A missing file must be reported");
}

void drawsOnlyInTheMenu() {
    Scene scene;
    scene.memory.write(Menu + 0x60u, std::int32_t{0});
    scene.framework.renderFrame();
    require(scene.framework.draws.empty(), "Nothing may be drawn with the menu closed");
    require(scene.framework.textures.size() == IconTextureCount, "Icons must be ready before the menu opens");
    scene.memory.write(Menu + 0x60u, std::int32_t{3});
    scene.framework.renderFrame();
    require(!scene.framework.draws.empty(), "The icons must appear with the menu");
    scene.framework.game.is_common_window_open = 1u;
    scene.framework.renderFrame();
    require(scene.framework.draws.empty(), "The icons must not cover a game dialog");
}

void dimsWithTheHelp() {
    Scene scene;
    const auto redAfter = [&](int milliseconds) {
        scene.now += std::chrono::milliseconds(milliseconds);
        scene.framework.renderFrame();
        require(scene.framework.draws.size() == caps::EffectSources.size(), "The help must not hide the icons");
        require(scene.framework.draws.front().tint >> 24u == 0xFFu, "The icons must stay opaque");
        return scene.framework.draws.front().tint & 0xFFu;
    };
    const std::uint32_t normal = redAfter(0);
    const auto dimmed = static_cast<std::uint32_t>(static_cast<float>(normal) * 0.44f + 0.5f);
    require(redAfter(1000) == normal, "The icons must start at full brightness");

    scene.memory.write(Help + 0x60u, std::int32_t{1});
    const std::uint32_t halfway = redAfter(75);
    require(halfway < normal && halfway > dimmed, "The change must be gradual");
    scene.memory.write(Help + 0x60u, std::int32_t{2});
    require(redAfter(75) == dimmed && redAfter(5000) == dimmed, "Expected 44 % with the help open");

    scene.memory.write(Help + 0x60u, std::int32_t{3});
    require(redAfter(75) == halfway, "The icons must recover gradually");
    require(redAfter(5000) == normal, "The icons must recover their colour");
    require(scene.log.size() == 3u && scene.log[1].find("dimmed by the help") != std::string::npos, "Wrong log");
}

void staysBehindTheConfirmation() {
    Scene scene;
    const std::uint32_t bright = scene.firstTint();
    const auto visibleIcons = [&](std::int32_t state) {
        scene.memory.write(Confirm + 0x60u, state);
        scene.now += std::chrono::seconds(1);
        scene.framework.renderFrame();
        for (const FakeFramework::Draw& draw : scene.framework.draws) {
            require(state == 0 || draw.y + draw.height <= 377.0f, "An icon covers the box");
        }
        return scene.framework.draws.size();
    };
    require(visibleIcons(1) == 6u, "Only the four rows above the box may stay");
    require(scene.framework.draws.front().tint != bright, "The visible icons must be dimmed");
    require(visibleIcons(2) == 6u && visibleIcons(3) == 6u, "The covered icons must stay hidden");
    require(scene.framework.draws.front().tint == bright, "The icons must recover while the box closes");
    require(visibleIcons(4) == 6u, "The covered icons must wait until the box is gone");
    require(visibleIcons(0) == caps::EffectSources.size(), "Every icon must return");
    require(scene.log[1].find("behind the confirmation") != std::string::npos, "Wrong log");
}

void startsBrightWhenTheMenuReopens() {
    Scene scene;
    scene.memory.write(Help + 0x60u, std::int32_t{2});
    scene.framework.renderFrame();
    scene.memory.write(Menu + 0x60u, std::int32_t{0});
    scene.memory.write(Help + 0x60u, std::int32_t{0});
    scene.framework.renderFrame();
    scene.memory.write(Menu + 0x60u, std::int32_t{3});
    scene.framework.renderFrame();
    const std::uint32_t reopened = scene.framework.draws.front().tint;
    scene.now += std::chrono::seconds(1);
    scene.framework.renderFrame();
    require(reopened == scene.framework.draws.front().tint, "The previous help must not dim the reopened menu");
}

void ignoresImpossibleValues() {
    Scene scene;
    scene.setPending(0u, -5);
    scene.setPending(1u, 100000);
    scene.framework.renderFrame();
    require(scene.framework.draws.size() == caps::EffectSources.size() - 2u, "Impossible values must not be drawn");
}

void readsTheTableAgainWhenReopened() {
    Scene scene;
    scene.framework.renderFrame();
    scene.memory.write(Menu + 0x60u, std::int32_t{0});
    scene.framework.renderFrame();
    scene.writeCurve(0x18u);
    scene.setPending(0u, 40);
    scene.memory.write(Menu + 0x60u, std::int32_t{3});
    scene.framework.renderFrame();
    require(scene.framework.draws.front().tint == Defaults.cappedTint, "The table was not read again");
}

void recreatesIconsWhenNeeded() {
    Scene scene;
    scene.framework.renderFrame();
    scene.framework.renderFrame();
    require(scene.framework.texturesCreated == static_cast<int>(IconTextureCount), "Icons must be reused");
    scene.framework.viewportWidth = 3840u;
    scene.framework.viewportHeight = 2160u;
    scene.framework.renderFrame();
    require(scene.framework.textures.size() == IconTextureCount, "The previous icons were not released");
    scene.framework.textures.clear();
    scene.framework.renderFrame();
    require(scene.framework.textures.size() == IconTextureCount && !scene.framework.draws.empty(),
            "Icons must return after losing the device");
}

void recoversFromTextureErrors() {
    Scene scene;
    scene.framework.texturesUntilFailure = 4;
    scene.framework.renderFrame();
    require(scene.framework.draws.empty() && scene.framework.textures.empty(), "A partial set must be released");
    scene.framework.texturesUntilFailure = -1;
    for (int frame = 0; frame < 61; ++frame) {
        scene.framework.renderFrame();
    }
    require(!scene.framework.draws.empty(), "It must try again later");
}

void logsOnlyChanges() {
    Scene scene;
    for (int frame = 0; frame < 50; ++frame) {
        scene.framework.renderFrame();
    }
    require(scene.log.size() == 1u && scene.log[0] == "DRAWING: viewport 1920x1080, stat limit 99", "Wrong log");
}

void scalesWithTheResolution() {
    const IndicatorLayout base(1920u, 1080u);
    require(base.iconSize() == 16u && base.iconPosition(0u, 0u).x == 814 && base.iconPosition(0u, 0u).y == 165,
            "Wrong position at 1080p");
    require(base.slotOf(0u, 1u) == 0u && base.slotOf(1u, 2u) == 2u &&
                base.slotOf(1u, 3u) == 1u && base.slotOf(2u, 3u) == 2u,
            "Two icons must use the outer slots");
    require(base.valueSize() == 16u && base.valuePosition(0u, 0u).x == 814 && base.valuePosition(0u, 0u).y == 181,
            "Wrong value at 1080p");
    const IndicatorLayout tiny(1920u, 1080u, {50, 0, 0});
    require(tiny.valueSize() == 12u && tiny.valuePosition(0u, 0u).x == 812, "Small icons need legible values");
    const IndicatorLayout huge(1920u, 1080u, {200, 0, 0});
    require(huge.valueSize() == 16u && huge.valuePosition(2u, 0u).y + 16 <= huge.iconPosition(3u, 0u).y,
            "Values must not reach the next row");
    require(base.iconPosition(7u, 2u).x == 850 && base.iconPosition(7u, 2u).y == 550, "Wrong last icon");
    const IndicatorLayout large(3840u, 2160u);
    require(large.iconSize() == 32u && large.iconPosition(0u, 0u).x == 1628 && large.iconPosition(0u, 0u).y == 330,
            "Wrong position at 2160p");
    const IndicatorLayout wide(2560u, 1080u);
    require(wide.iconPosition(0u, 0u).x == 814 + 320, "A wider screen must keep the menu centred");
}

void usesTheRoomOfSpreadColumns() {
    const IndicatorLayout base(1920u, 1080u, {}, true);
    require(base.iconSize() == 20u && base.iconPosition(0u, 0u).x == 773 && base.iconPosition(0u, 0u).y == 163 &&
                base.iconPosition(0u, 2u).x == 837,
            "Wrong icons");
    require(base.slotOf(1u, 2u) == 1u && base.slotOf(2u, 3u) == 2u, "The icons must line up in columns");
    require(base.valueSize() == 16u && base.valuePosition(0u, 0u).x == 775 && base.valuePosition(0u, 0u).y == 183,
            "Wrong value");
    for (std::size_t stat = 0u; stat < 7u; ++stat) {
        require(base.valuePosition(stat, 0u).y + 16 <= base.iconPosition(stat + 1u, 0u).y, "A value reaches the next row");
    }
    require(!base.isBehindConfirm(3u, 0u) && base.isBehindConfirm(4u, 2u), "Wrong rows behind the box");
    const IndicatorLayout small(1920u, 1080u, {50, 0, 0}, true);
    require(small.iconSize() == 10u && small.valueSize() == 12u && small.iconPosition(0u, 1u).x == 805, "Small icons");
    const IndicatorLayout huge(1920u, 1080u, {200, 0, 0}, true);
    require(huge.iconPosition(0u, 1u).x - huge.iconPosition(0u, 0u).x >= 40, "Large icons must not overlap");
}

void drawsDistinctIconsWithinTheirCanvas() {
    for (const std::uint32_t size : {8u, 11u, 16u, 21u, 32u}) {
        std::set<std::vector<std::uint8_t>> images;
        for (std::size_t index = 0u; index < IconTextureCount; ++index) {
            const IconImage image = index < caps::EffectCount
                                        ? rasterizeEffect(static_cast<caps::Effect>(index), size)
                                        : rasterizeGlyph(Glyphs[index - caps::EffectCount], size);
            require(image.width == size + 2u * image.padding && image.height == image.width &&
                        image.rgba.size() == image.width * image.height * 4u,
                    "Wrong image size");
            int lightPixels = 0;
            for (std::uint32_t y = 0u; y < image.height; ++y) {
                for (std::uint32_t x = 0u; x < image.width; ++x) {
                    const std::uint8_t* pixel = &image.rgba[(y * image.width + x) * 4u];
                    lightPixels += pixel[0] > 128u && pixel[3] > 200u ? 1 : 0;
                    const bool isEdge = x == 0u || y == 0u || x + 1u == image.width || y + 1u == image.height;
                    require(!isEdge || pixel[3] < 24u, "Icon or shadow cut at the edge, size " + std::to_string(size));
                }
            }
            // The decimal point is a single blurred pixel below 720p.
            require(lightPixels > 0 || (index + 1u == IconTextureCount && size < 11u), "Empty icon");
            images.insert(image.rgba);
        }
        require(images.size() == IconTextureCount, "Two icons are identical");
    }
}

} // namespace

int main(int argc, char** argv) {
    if (argc != 2) {
        std::cerr << "Usage: IndicatorOverlayTest <Nioh1StatCaps.ini>\n";
        return 2;
    }
    shippedSettings = argv[1];
    return test::runTests({{"registers a passive surface", registersAPassiveSurface},
                           {"draws one icon per effect", drawsOneIconPerEffect},
                           {"colors follow the pending value", colorsFollowThePendingValue},
                           {"stays neutral until raised", staysNeutralUntilRaised},
                           {"ignores the game preview", ignoresTheGamePreview},
                           {"applies the settings", appliesTheSettings},
                           {"colors the panel numbers", colorsThePanelNumbers},
                           {"leaves the numbers alone when off", leavesTheNumbersAloneWhenOff},
                           {"makes room for the icons", makesRoomForTheIcons},
                           {"spreads only for the icons", spreadsOnlyForTheIcons},
                           {"draws icons without the panel", drawsIconsWithoutThePanel},
                           {"parses settings", parsesSettings},
                           {"turns each part off", turnsEachPartOff},
                           {"shows what each stat adds to a shared effect", showsWhatEachStatAddsToASharedEffect},
                           {"hides the shared values", hidesTheSharedValues},
                           {"applies the size only once", appliesTheSizeOnlyOnce},
                           {"hides only what the confirmation covers", hidesOnlyWhatTheConfirmationCovers},
                           {"parses the visibility and placement", parsesTheVisibilityAndPlacement},
                           {"keeps defaults for invalid lines", keepsDefaultsForInvalidLines},
                           {"ships the defaults", shipsTheDefaults},
                           {"draws only in the menu", drawsOnlyInTheMenu},
                           {"dims with the help", dimsWithTheHelp},
                           {"stays behind the confirmation", staysBehindTheConfirmation},
                           {"starts bright when the menu reopens", startsBrightWhenTheMenuReopens},
                           {"ignores impossible values", ignoresImpossibleValues},
                           {"reads the table again when reopened", readsTheTableAgainWhenReopened},
                           {"recreates icons when needed", recreatesIconsWhenNeeded},
                           {"recovers from texture errors", recoversFromTextureErrors},
                           {"logs only changes", logsOnlyChanges},
                           {"scales with the resolution", scalesWithTheResolution},
                           {"uses the room of spread columns", usesTheRoomOfSpreadColumns},
                           {"draws distinct icons within their canvas", drawsDistinctIconsWithinTheirCanvas}});
}
