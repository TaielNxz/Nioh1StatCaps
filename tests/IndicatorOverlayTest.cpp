#include "FakeFramework.h"
#include "FakeGame.h"
#include "TestSupport.h"
#include "overlay/IconRaster.h"
#include "overlay/IndicatorLayout.h"
#include "overlay/IndicatorOverlay.h"

#include <cmath>
#include <set>

namespace {

using namespace nioh::statcaps;
using namespace nioh::statcaps::overlay;
using namespace nioh::statcaps::test::fake;
using test::FakeFramework;
using test::FakeMemory;
using test::require;

constexpr std::size_t IconTextureCount = 10u;

struct Scene {
    FakeMemory memory = makeGame();
    FakeFramework framework;
    std::vector<std::string> log;
    IndicatorOverlay overlay{framework.api, memory, ImageBase, [this](const std::string& line) { log.push_back(line); }};

    Scene() { require(overlay.registerSurface(), "Registration failed"); }

    // Invented curve: grows by 4 up to 20, by 2 up to 40, by 0 from there.
    void writeCurve(std::size_t column) {
        std::uint16_t value = 0u;
        for (std::size_t row = 0u; row < 1000u; ++row) {
            memory.write(Table + column + 88u * row, value);
            value = static_cast<std::uint16_t>(value + (row < 20u ? 4 : row < 40u ? 2 : 0));
        }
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
    require(firstTint(19) == bandTint(caps::CapBand::Full), "Expected green at 19");
    require(firstTint(20) == bandTint(caps::CapBand::Reduced), "Expected yellow at 20");
    require(firstTint(40) == bandTint(caps::CapBand::Capped), "Expected red at 40");
    require(scene.framework.draws.size() == caps::EffectSources.size(), "A capped effect only changes colour");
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
    require(scene.framework.draws.front().tint == bandTint(caps::CapBand::Capped), "The table was not read again");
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
    require(base.iconPosition(7u, 2u).x == 850 && base.iconPosition(7u, 2u).y == 550, "Wrong last icon");
    const IndicatorLayout large(3840u, 2160u);
    require(large.iconSize() == 32u && large.iconPosition(0u, 0u).x == 1628 && large.iconPosition(0u, 0u).y == 330,
            "Wrong position at 2160p");
    const IndicatorLayout wide(2560u, 1080u);
    require(wide.iconPosition(0u, 0u).x == 814 + 320, "A wider screen must keep the menu centred");
}

void drawsDistinctIconsWithinTheirCanvas() {
    for (const std::uint32_t size : {8u, 11u, 16u, 21u, 32u}) {
        std::set<std::vector<std::uint8_t>> images;
        for (std::size_t effect = 0u; effect < IconTextureCount; ++effect) {
            const IconImage image = rasterizeEffect(static_cast<caps::Effect>(effect), size);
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
            require(lightPixels > 0, "Empty icon");
            images.insert(image.rgba);
        }
        require(images.size() == IconTextureCount, "Two icons are identical");
    }
}

} // namespace

int main() {
    return test::runTests({{"registers a passive surface", registersAPassiveSurface},
                           {"draws one icon per effect", drawsOneIconPerEffect},
                           {"colors follow the pending value", colorsFollowThePendingValue},
                           {"draws only in the menu", drawsOnlyInTheMenu},
                           {"ignores impossible values", ignoresImpossibleValues},
                           {"reads the table again when reopened", readsTheTableAgainWhenReopened},
                           {"recreates icons when needed", recreatesIconsWhenNeeded},
                           {"recovers from texture errors", recoversFromTextureErrors},
                           {"logs only changes", logsOnlyChanges},
                           {"scales with the resolution", scalesWithTheResolution},
                           {"draws distinct icons within their canvas", drawsDistinctIconsWithinTheirCanvas}});
}
