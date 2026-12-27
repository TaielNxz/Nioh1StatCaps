// Runs the real overlay against a fake game and framework, and saves what it
// draws as raw RGBA with straight alpha. Local aid to compare it with a
// screenshot: neither its input nor its output belong in Git.
#include "FakeFramework.h"
#include "FakeGame.h"
#include "FakePanel.h"
#include "TableCsv.h"
#include "overlay/IndicatorOverlay.h"

#include <cstdlib>
#include <fstream>
#include <iostream>

using namespace nioh::statcaps;
using namespace nioh::statcaps::test::fake;

namespace {

void blend(std::vector<float>& canvas, std::uint32_t canvasWidth, const test::FakeFramework::Texture& texture,
           const test::FakeFramework::Draw& draw) {
    const std::size_t canvasHeight = canvas.size() / 4u / canvasWidth;
    for (std::uint32_t y = 0u; y < texture.height; ++y) {
        for (std::uint32_t x = 0u; x < texture.width; ++x) {
            const auto targetX = static_cast<std::size_t>(draw.x) + x;
            const auto targetY = static_cast<std::size_t>(draw.y) + y;
            if (targetX >= canvasWidth || targetY >= canvasHeight) {
                continue;
            }
            const std::uint8_t* source = &texture.rgba[(y * texture.width + x) * 4u];
            float* target = &canvas[(targetY * canvasWidth + targetX) * 4u];
            const float alpha = static_cast<float>(source[3]) / 255.0f;
            const float result = alpha + target[3] * (1.0f - alpha);
            for (std::uint32_t channel = 0u; channel < 3u && result > 0.0f; ++channel) {
                const float tint = static_cast<float>((draw.tint >> (8u * channel)) & 0xFFu) / 255.0f;
                const float color = static_cast<float>(source[channel]) * tint;
                target[channel] = (color * alpha + target[channel] * target[3] * (1.0f - alpha)) / result;
            }
            target[3] = result;
        }
    }
}

} // namespace

int main(int argc, char** argv) {
    std::vector<std::uint8_t> table;
    if (argc < 21 || argc > 23 || !tools::loadTable(argv[1], table)) {
        std::cerr << "Usage: OverlayPreview <levelup-table.csv> <output.rgba> <width> <height> <8 pending> <8 confirmed> [help|confirm|menu] [settings.ini]\n";
        return 2;
    }
    test::FakeMemory memory = makeGame();
    for (std::size_t offset = 0u; offset < table.size(); ++offset) {
        memory.write(Table + offset, table[offset]);
    }
    for (int stat = 0; stat < 8; ++stat) {
        memory.write(Menu + 0x74u + 4u * static_cast<std::uintptr_t>(stat), std::int32_t{std::atoi(argv[5 + stat])});
        memory.write(SaveData + 0xAE5C8u + 4u * static_cast<std::uintptr_t>(stat),
                     std::int32_t{std::atoi(argv[13 + stat])});
    }

    const std::string window = argc > 21 ? argv[21] : "menu";
    if (window != "menu") {
        memory.write((window == "confirm" ? Confirm : Help) + 0x60u, std::int32_t{2});
    }

    addPanel(memory);
    addColumns(memory);

    test::FakeFramework framework;
    framework.viewportWidth = static_cast<std::uint32_t>(std::atoi(argv[3]));
    framework.viewportHeight = static_cast<std::uint32_t>(std::atoi(argv[4]));
    const FakeColorWriter writer(memory);
    const FakeColumnWriter columnWriter(memory);
    overlay::IndicatorOverlay indicators(framework.api, memory, writer, columnWriter, ImageBase,
                                         [](const std::string& line) { std::cout << line << "\n"; },
                                         [=] {
                                             return argc == 23 ? overlay::loadIconSettings(argv[22]).settings
                                                               : overlay::IconSettings{};
                                         });
    indicators.registerSurface();
    framework.renderFrame();

    std::vector<float> canvas(std::size_t{framework.viewportWidth} * framework.viewportHeight * 4u);
    for (const test::FakeFramework::Draw& draw : framework.draws) {
        blend(canvas, framework.viewportWidth, framework.textures.at(draw.texture), draw);
    }
    std::ofstream output(argv[2], std::ios::binary | std::ios::trunc);
    for (std::size_t index = 0u; index < canvas.size(); ++index) {
        const float value = index % 4u == 3u ? canvas[index] * 255.0f : canvas[index];
        output.put(static_cast<char>(static_cast<unsigned char>(value + 0.5f)));
    }
    return framework.draws.empty() ? 1 : 0;
}
