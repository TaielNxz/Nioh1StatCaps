#pragma once

#include "Nioh1UiFrameworkApi.h"

#include <cstdint>
#include <map>
#include <string>
#include <vector>

// Minimal stand-in for Nioh1UiFramework that records what is drawn.
namespace nioh::statcaps::test {

struct FakeFramework {
    struct Texture {
        std::uint32_t width = 0u;
        std::uint32_t height = 0u;
        std::vector<std::uint8_t> rgba;
    };
    struct Draw {
        NiohUiTextureHandle texture;
        float x;
        float y;
        float width;
        float height;
        std::uint32_t tint;
    };

    std::uint32_t capabilities = NIOH_UI_CAP_RENDER_READY;
    std::uint32_t viewportWidth = 1920u;
    std::uint32_t viewportHeight = 1080u;
    int texturesUntilFailure = -1;
    int texturesCreated = 0;
    std::map<NiohUiTextureHandle, Texture> textures;
    std::vector<Draw> draws;
    NiohUiSurfaceDescV1 surface{};
    NiohUiGameContext game{};
    NiohUiFrameworkApiV1 api{};

    static FakeFramework*& current() {
        static FakeFramework* instance = nullptr;
        return instance;
    }

    FakeFramework() {
        current() = this;
        game.struct_size = sizeof(game);
        api.struct_size = sizeof(api);
        api.api_version = NIOH_UI_FRAMEWORK_API_VERSION_1;
        api.get_capabilities = []() -> std::uint32_t { return current()->capabilities; };
        api.register_surface = [](const NiohUiSurfaceDescV1* desc, NiohUiSurfaceHandle* handle) -> std::uint8_t {
            current()->surface = *desc;
            *handle = 1u;
            return 1u;
        };
        api.create_texture_rgba = [](std::uint32_t width, std::uint32_t height,
                                     const std::uint8_t* pixels) -> NiohUiTextureHandle {
            FakeFramework& self = *current();
            if (self.texturesUntilFailure == 0) {
                return 0u;
            }
            --self.texturesUntilFailure;
            const auto handle = static_cast<NiohUiTextureHandle>(++self.texturesCreated);
            self.textures[handle] = {width, height, {pixels, pixels + width * height * 4u}};
            return handle;
        };
        api.get_texture_info = [](NiohUiTextureHandle handle, NiohUiTextureInfoV1* info) -> std::uint8_t {
            const auto found = current()->textures.find(handle);
            if (found == current()->textures.end()) {
                return 0u;
            }
            info->width = found->second.width;
            info->height = found->second.height;
            return 1u;
        };
        api.release_texture = [](NiohUiTextureHandle handle) -> std::uint8_t {
            return current()->textures.erase(handle) != 0u ? 1u : 0u;
        };
        api.draw_get_viewport = [](NiohUiDrawContext*, std::uint32_t* width, std::uint32_t* height) {
            *width = current()->viewportWidth;
            *height = current()->viewportHeight;
        };
        api.draw_image = [](NiohUiDrawContext*, NiohUiTextureHandle texture, float x, float y, float width,
                            float height, std::uint32_t tint) {
            current()->draws.push_back({texture, x, y, width, height, tint});
        };
    }

    FakeFramework(const FakeFramework&) = delete;
    FakeFramework& operator=(const FakeFramework&) = delete;

    void renderFrame() {
        draws.clear();
        surface.on_render(reinterpret_cast<NiohUiDrawContext*>(this), &game, surface.user_data);
    }
};

} // namespace nioh::statcaps::test
