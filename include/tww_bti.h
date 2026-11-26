#pragma once
#include <cstdint>
#include <vector>

namespace tww::tex {

enum class Format : uint8_t {
    I4     = 0x0,
    I8     = 0x1,
    IA4    = 0x2,
    IA8    = 0x3,
    RGB565 = 0x4,
    RGB5A3 = 0x5,
    RGBA8  = 0x6,
    CMPR   = 0xE
};

struct DecodedTexture {
    uint16_t width  = 0;
    uint16_t height = 0;
    uint8_t  format = 0;
    // Pixels em ordem ARGB 32-bit (0xAARRGGBB) prontos para upload em D3D9
    std::vector<uint32_t> argb_pixels;
};

bool decode_bti(const uint8_t* data, size_t size, DecodedTexture& out_tex);

} // namespace tww::tex