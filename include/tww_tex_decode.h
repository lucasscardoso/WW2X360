// include/tww_tex_decode.h
#pragma once

#include <cstddef>
#include <cstdint>

namespace hal_tww {

// Decodifica textura GameCube CMPR (0xE) para buffer RGBA8 (4 bytes por pixel: R, G, B, A).
// Buffer de saida alocado via AllocAligned(..., 32) — liberar com FreeAligned().
bool DecodeCmprToRgba8(const uint8_t* cmprData, size_t cmprSize,
                       uint16_t width, uint16_t height,
                       uint8_t** outRgba, size_t* outRgbaSize);

} // namespace hal_tww