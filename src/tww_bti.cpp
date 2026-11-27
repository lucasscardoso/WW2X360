#include "tww_bti.h"
#include <cstring>
#include <cstdio>

namespace tww::tex {

namespace {

uint16_t read_be16(const uint8_t* p) {
    return static_cast<uint16_t>(
        (static_cast<uint16_t>(p[0]) << 8) |
        (static_cast<uint16_t>(p[1]))
    );
}

uint32_t read_be32(const uint8_t* p) {
    return (static_cast<uint32_t>(p[0]) << 24) |
           (static_cast<uint32_t>(p[1]) << 16) |
           (static_cast<uint32_t>(p[2]) << 8)  |
           (static_cast<uint32_t>(p[3]));
}

inline uint8_t expand_4_to_8(uint8_t v4) {
    v4 &= 0x0F;
    return static_cast<uint8_t>((v4 << 4) | v4);
}

uint32_t rgb565_to_argb(uint16_t c, uint8_t a = 0xFF) {
    uint32_t r = ((c >> 11) & 0x1F) * 255 / 31;
    uint32_t g = ((c >> 5)  & 0x3F) * 255 / 63;
    uint32_t b = (c & 0x1F)         * 255 / 31;
    return (static_cast<uint32_t>(a) << 24) | (r << 16) | (g << 8) | b;
}

void decode_ia4_surface(const uint8_t* src, size_t src_size,
                        uint32_t w, uint32_t h, std::vector<uint32_t>& out) {
    // IA4 usa tiles de 8x4 pixels, 1 byte por pixel -> 32 bytes por tile
    const uint32_t tile_w = 8;
    const uint32_t tile_h = 4;
    const size_t tile_bytes = static_cast<size_t>(tile_w) * tile_h;

    size_t offset = 0;
    for (uint32_t ty = 0; ty < h; ty += tile_h) {
        for (uint32_t tx = 0; tx < w; tx += tile_w) {
            if (offset + tile_bytes > src_size) {
                return;
            }
            for (uint32_t by = 0; by < tile_h; ++by) {
                for (uint32_t bx = 0; bx < tile_w; ++bx) {
                    uint8_t b = src[offset++];
                    uint8_t a = expand_4_to_8(static_cast<uint8_t>(b >> 4));
                    uint8_t i = expand_4_to_8(b);
                    uint32_t x = tx + bx;
                    uint32_t y = ty + by;
                    if (x < w && y < h) {
                        out[y * w + x] =
                            (static_cast<uint32_t>(a) << 24) |
                            (static_cast<uint32_t>(i) << 16) |
                            (static_cast<uint32_t>(i) << 8)  |
                            (static_cast<uint32_t>(i));
                    }
                }
            }
        }
    }
}

// Decodifica um bloco 4x4 de CMPR (GameCube usa sub-blocos 2x2 em ordem Big-Endian)
void decode_cmpr_block(const uint8_t* block, uint32_t bx, uint32_t by,
                       uint32_t tex_w, uint32_t tex_h, std::vector<uint32_t>& out) {
    uint16_t c0 = read_be16(block + 0);
    uint16_t c1 = read_be16(block + 2);
    uint32_t bits = read_be32(block + 4);

    uint32_t pal[4]{};
    pal[0] = rgb565_to_argb(c0, 0xFF);
    pal[1] = rgb565_to_argb(c1, 0xFF);

    uint32_t r0 = (pal[0] >> 16) & 0xFF, g0 = (pal[0] >> 8) & 0xFF, b0 = pal[0] & 0xFF;
    uint32_t r1 = (pal[1] >> 16) & 0xFF, g1 = (pal[1] >> 8) & 0xFF, b1 = pal[1] & 0xFF;

    if (c0 > c1) {
        pal[2] = 0xFF000000u | (((2 * r0 + r1) / 3) << 16) | (((2 * g0 + g1) / 3) << 8) | ((2 * b0 + b1) / 3);
        pal[3] = 0xFF000000u | (((r0 + 2 * r1) / 3) << 16) | (((g0 + 2 * g1) / 3) << 8) | ((b0 + 2 * b1) / 3);
    } else {
        pal[2] = 0xFF000000u | (((r0 + r1) / 2) << 16) | (((g0 + g1) / 2) << 8) | ((b0 + b1) / 2);
        pal[3] = 0x00000000u; // Transparente
    }

    for (uint32_t py = 0; py < 4; ++py) {
        for (uint32_t px = 0; px < 4; ++px) {
            uint32_t shift = 30 - (py * 8 + px * 2);
            uint32_t idx = (bits >> shift) & 0x3;
            uint32_t x = bx + px;
            uint32_t y = by + py;
            if (x < tex_w && y < tex_h) {
                out[y * tex_w + x] = pal[idx];
            }
        }
    }
}

void decode_cmpr_surface(const uint8_t* src, size_t src_size,
                         uint32_t w, uint32_t h, std::vector<uint32_t>& out) {
    // CMPR usa tiles de 8x8 pixels, compostos por 4 sub-blocos 4x4 (cada sub-bloco = 8 bytes -> tile = 32 bytes)
    const uint32_t tile_w = 8;
    const uint32_t tile_h = 8;
    const size_t tile_bytes = 32;

    size_t offset = 0;
    for (uint32_t ty = 0; ty < h; ty += tile_h) {
        for (uint32_t tx = 0; tx < w; tx += tile_w) {
            if (offset + tile_bytes > src_size) return;
            const uint8_t* tptr = src + offset;
            decode_cmpr_block(tptr + 0,  tx + 0, ty + 0, w, h, out);
            decode_cmpr_block(tptr + 8,  tx + 4, ty + 0, w, h, out);
            decode_cmpr_block(tptr + 16, tx + 0, ty + 4, w, h, out);
            decode_cmpr_block(tptr + 24, tx + 4, ty + 4, w, h, out);
            offset += tile_bytes;
        }
    }
}

} // namespace

bool decode_bti(const uint8_t* data, size_t size, DecodedTexture& out_tex) {
    // Cabeçalho BTI padrão tem 32 bytes (0x20)
    if (!data || size < 32) {
        std::printf("[BTI][ERR] Buffer invalido ou menor que 32 bytes.\n");
        return false;
    }

    uint8_t fmt = data[0];
    uint16_t w = read_be16(data + 2);
    uint16_t h = read_be16(data + 4);
    uint32_t tex_offset = read_be32(data + 28);

    if (w == 0 || h == 0 || tex_offset >= size) {
        std::printf("[BTI][ERR] Dimensoes ou offset invalidos (w=%u, h=%u, off=%u, sz=%zu).\n",
                    w, h, tex_offset, size);
        return false;
    }

    out_tex.width  = w;
    out_tex.height = h;
    out_tex.format = fmt;
    out_tex.argb_pixels.assign(static_cast<size_t>(w) * h, 0xFFFF00FF); // Magenta de fallback

    const uint8_t* tex_data = data + tex_offset;
    size_t avail = size - tex_offset;

    if (fmt == static_cast<uint8_t>(Format::IA4)) {
        decode_ia4_surface(tex_data, avail, w, h, out_tex.argb_pixels);
        return true;
    }

    if (fmt == static_cast<uint8_t>(Format::CMPR)) {
        decode_cmpr_surface(tex_data, avail, w, h, out_tex.argb_pixels);
        return true;
    }

    std::printf("[BTI][WARN] Formato 0x%02X ainda nao implementado no decodificador base.\n", fmt);
    return false;
}

} // namespace tww::tex