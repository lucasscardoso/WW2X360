// src/tww_tex_decode.cpp
#include "tww_tex_decode.h"
#include "hal_tww_bridge.h"

#include <cstring>

namespace {

uint16_t Be16(const uint8_t* p) {
    return static_cast<uint16_t>((static_cast<uint16_t>(p[0]) << 8) |
                                  static_cast<uint16_t>(p[1]));
}

void ExpandRgb565(uint16_t c, uint8_t& r, uint8_t& g, uint8_t& b) {
    const uint8_t r5 = static_cast<uint8_t>((c >> 11) & 0x1Fu);
    const uint8_t g6 = static_cast<uint8_t>((c >> 5)  & 0x3Fu);
    const uint8_t b5 = static_cast<uint8_t>( c        & 0x1Fu);
    r = static_cast<uint8_t>((r5 << 3) | (r5 >> 2));
    g = static_cast<uint8_t>((g6 << 2) | (g6 >> 4));
    b = static_cast<uint8_t>((b5 << 3) | (b5 >> 2));
}

} // namespace

namespace hal_tww {

bool DecodeCmprToRgba8(const uint8_t* cmprData, size_t cmprSize,
                       uint16_t width, uint16_t height,
                       uint8_t** outRgba, size_t* outRgbaSize) {
    *outRgba = nullptr;
    *outRgbaSize = 0;

    if (!cmprData || width == 0 || height == 0) {
        return false;
    }

    const size_t w = static_cast<size_t>(width);
    const size_t h = static_cast<size_t>(height);
    const size_t expectedCmprBytes = ((w + 3u) / 4u) * ((h + 3u) / 4u) * 8u;
    if (cmprSize < expectedCmprBytes) {
        return false;
    }

    const size_t rgbaBytes = w * h * 4u;
    uint8_t* dst = static_cast<uint8_t*>(AllocAligned(rgbaBytes, 32));
    if (!dst) {
        return false;
    }
    std::memset(dst, 0, rgbaBytes);

    const size_t tilesX = (w + 7u) / 8u;
    const size_t tilesY = (h + 7u) / 8u;
    const uint8_t* src = cmprData;

    for (size_t ty = 0; ty < tilesY; ++ty) {
        for (size_t tx = 0; tx < tilesX; ++tx) {
            // Cada tile 8x8 tem 4 sub-blocos 4x4: (0,0), (4,0), (0,4), (4,4)
            for (size_t sub = 0; sub < 4u; ++sub) {
                const size_t subX = (sub & 1u) * 4u;
                const size_t subY = ((sub >> 1u) & 1u) * 4u;

                const uint16_t c0 = Be16(src + 0);
                const uint16_t c1 = Be16(src + 2);
                const uint32_t idxBits =
                    (static_cast<uint32_t>(src[4]) << 24) |
                    (static_cast<uint32_t>(src[5]) << 16) |
                    (static_cast<uint32_t>(src[6]) << 8)  |
                     static_cast<uint32_t>(src[7]);
                src += 8u;

                uint8_t pal[4][4] = {};
                ExpandRgb565(c0, pal[0][0], pal[0][1], pal[0][2]);
                pal[0][3] = 255u;

                ExpandRgb565(c1, pal[1][0], pal[1][1], pal[1][2]);
                pal[1][3] = 255u;

                if (c0 > c1) {
                    pal[2][0] = static_cast<uint8_t>((2u * pal[0][0] + pal[1][0]) / 3u);
                    pal[2][1] = static_cast<uint8_t>((2u * pal[0][1] + pal[1][1]) / 3u);
                    pal[2][2] = static_cast<uint8_t>((2u * pal[0][2] + pal[1][2]) / 3u);
                    pal[2][3] = 255u;

                    pal[3][0] = static_cast<uint8_t>((pal[0][0] + 2u * pal[1][0]) / 3u);
                    pal[3][1] = static_cast<uint8_t>((pal[0][1] + 2u * pal[1][1]) / 3u);
                    pal[3][2] = static_cast<uint8_t>((pal[0][2] + 2u * pal[1][2]) / 3u);
                    pal[3][3] = 255u;
                } else {
                    pal[2][0] = static_cast<uint8_t>((pal[0][0] + pal[1][0]) / 2u);
                    pal[2][1] = static_cast<uint8_t>((pal[0][1] + pal[1][1]) / 2u);
                    pal[2][2] = static_cast<uint8_t>((pal[0][2] + pal[1][2]) / 2u);
                    pal[2][3] = 255u;

                    pal[3][0] = 0u;
                    pal[3][1] = 0u;
                    pal[3][2] = 0u;
                    pal[3][3] = 0u;
                }

                for (size_t py = 0; py < 4u; ++py) {
                    const size_t dstY = ty * 8u + subY + py;
                    if (dstY >= h) {
                        continue;
                    }
                    for (size_t px = 0; px < 4u; ++px) {
                        const size_t dstX = tx * 8u + subX + px;
                        if (dstX >= w) {
                            continue;
                        }
                        const size_t bitShift = (15u - (py * 4u + px)) * 2u;
                        const uint8_t code = static_cast<uint8_t>((idxBits >> bitShift) & 0x3u);

                        uint8_t* outPx = dst + (dstY * w + dstX) * 4u;
                        outPx[0] = pal[code][0]; // R
                        outPx[1] = pal[code][1]; // G
                        outPx[2] = pal[code][2]; // B
                        outPx[3] = pal[code][3]; // A
                    }
                }
            }
        }
    }

    *outRgba = dst;
    *outRgbaSize = rgbaBytes;
    return true;
}

} // namespace hal_tww