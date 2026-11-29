#pragma once

#include <cstddef>
#include <cstdint>

namespace hal_tww {

struct J3d2TextureInfo {
    uint32_t index;
    uint8_t format;
    uint16_t width;
    uint16_t height;
    size_t btiImageSize;
    const uint8_t* headerPtr;
    const uint8_t* dataPtr;
};

struct J3d2ModelView {
    const uint8_t* bytes = nullptr;
    size_t size = 0;

    const J3d2TextureInfo* textures = nullptr;
    size_t textureCount = 0;
};

bool ParseJ3d2(const uint8_t* data, size_t size, J3d2ModelView& outModel);
void FreeJ3d2(J3d2ModelView& model);

bool BuildStandaloneBtiFromJ3d2Texture(const J3d2TextureInfo& texInfo,
                                      uint8_t** outBtiBytes,
                                      size_t* outBtiSize);

bool RunD3d9Tex1Viewer(const J3d2ModelView& model, int width, int height);

} // namespace hal_tww