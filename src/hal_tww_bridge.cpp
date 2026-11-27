#include "hal_tww_bridge.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

namespace {

hal_tww::Config g_Config{};
bool g_Initialized = false;

// Formatos BTI comuns do GameCube (GXTexFmt)
constexpr uint8_t kBtiFormatI4     = 0x0;
constexpr uint8_t kBtiFormatI8     = 0x1;
constexpr uint8_t kBtiFormatIA4    = 0x2;
constexpr uint8_t kBtiFormatIA8    = 0x3;
constexpr uint8_t kBtiFormatRGB565 = 0x4;
constexpr uint8_t kBtiFormatRGB5A3 = 0x5;
constexpr uint8_t kBtiFormatRGBA8  = 0x6;
constexpr uint8_t kBtiFormatCMPR   = 0xE;

// Cabecalho minimo de um arquivo .bti (32 bytes, Big-Endian)
constexpr size_t kBtiHeaderSize = 0x20;

uint16_t ReadBe16(const uint8_t* p) {
    return static_cast<uint16_t>((static_cast<uint16_t>(p[0]) << 8) |
                                  static_cast<uint16_t>(p[1]));
}

uint32_t ReadBe32(const uint8_t* p) {
    return (static_cast<uint32_t>(p[0]) << 24) |
           (static_cast<uint32_t>(p[1]) << 16) |
           (static_cast<uint32_t>(p[2]) << 8)  |
            static_cast<uint32_t>(p[3]);
}

inline void WriteRgba8(uint8_t* dst, uint32_t width, uint32_t x, uint32_t y,
                       uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    const size_t idx = (static_cast<size_t>(y) * width + x) * 4;
    dst[idx + 0] = r;
    dst[idx + 1] = g;
    dst[idx + 2] = b;
    dst[idx + 3] = a;
}

// Decodifica IA4: cada byte contem 4 bits de intensidade (alto) e 4 bits de alfa (baixo).
// Blocos de tiles no GameCube para IA4 sao 8x4 pixels.
bool DecodeIA4(const uint8_t* src, size_t srcSize, uint8_t* dst,
               uint32_t width, uint32_t height) {
    const uint32_t tileW = 8;
    const uint32_t tileH = 4;
    const size_t expectedSize = static_cast<size_t>(width) * height;
    if (srcSize < expectedSize) {
        return false;
    }

    size_t offset = 0;
    for (uint32_t ty = 0; ty < height; ty += tileH) {
        for (uint32_t tx = 0; tx < width; tx += tileW) {
            for (uint32_t py = 0; py < tileH; ++py) {
                for (uint32_t px = 0; px < tileW; ++px) {
                    if (offset >= srcSize) return false;
                    const uint8_t b = src[offset++];
                    const uint8_t a4 = b & 0x0F;
                    const uint8_t i4 = (b >> 4) & 0x0F;

                    const uint8_t a8 = static_cast<uint8_t>((a4 << 4) | a4);
                    const uint8_t i8 = static_cast<uint8_t>((i4 << 4) | i4);

                    const uint32_t x = tx + px;
                    const uint32_t y = ty + py;
                    if (x < width && y < height) {
                        WriteRgba8(dst, width, x, y, i8, i8, i8, a8);
                    }
                }
            }
        }
    }
    return true;
}

// Decodifica RGB5A3: tiles de 4x4 pixels (2 bytes BE por pixel).
// Se bit 15 == 1: RGB555 opaco (A=255). Se bit 15 == 0: ARGB3444.
bool DecodeRGB5A3(const uint8_t* src, size_t srcSize, uint8_t* dst,
                  uint32_t width, uint32_t height) {
    const uint32_t tileW = 4;
    const uint32_t tileH = 4;
    const size_t expectedSize = static_cast<size_t>(width) * height * 2;
    if (srcSize < expectedSize) {
        return false;
    }

    size_t offset = 0;
    for (uint32_t ty = 0; ty < height; ty += tileH) {
        for (uint32_t tx = 0; tx < width; tx += tileW) {
            for (uint32_t py = 0; py < tileH; ++py) {
                for (uint32_t px = 0; px < tileW; ++px) {
                    if (offset + 2 > srcSize) return false;
                    const uint16_t val = ReadBe16(src + offset);
                    offset += 2;

                    uint8_t r = 0, g = 0, b = 0, a = 255;
                    if (val & 0x8000u) {
                        const uint8_t r5 = (val >> 10) & 0x1Fu;
                        const uint8_t g5 = (val >> 5)  & 0x1Fu;
                        const uint8_t b5 =  val        & 0x1Fu;
                        r = static_cast<uint8_t>((r5 << 3) | (r5 >> 2));
                        g = static_cast<uint8_t>((g5 << 3) | (g5 >> 2));
                        b = static_cast<uint8_t>((b5 << 3) | (b5 >> 2));
                        a = 255;
                    } else {
                        const uint8_t a3 = (val >> 12) & 0x07u;
                        const uint8_t r4 = (val >> 8)  & 0x0Fu;
                        const uint8_t g4 = (val >> 4)  & 0x0Fu;
                        const uint8_t b4 =  val        & 0x0Fu;
                        a = static_cast<uint8_t>((a3 << 5) | (a3 << 2) | (a3 >> 1));
                        r = static_cast<uint8_t>((r4 << 4) | r4);
                        g = static_cast<uint8_t>((g4 << 4) | g4);
                        b = static_cast<uint8_t>((b4 << 4) | b4);
                    }

                    const uint32_t x = tx + px;
                    const uint32_t y = ty + py;
                    if (x < width && y < height) {
                        WriteRgba8(dst, width, x, y, r, g, b, a);
                    }
                }
            }
        }
    }
    return true;
}

inline void ExpandRgb565(uint16_t c, uint8_t& r, uint8_t& g, uint8_t& b) {
    const uint8_t r5 = (c >> 11) & 0x1Fu;
    const uint8_t g6 = (c >> 5)  & 0x3Fu;
    const uint8_t b5 =  c        & 0x1Fu;
    r = static_cast<uint8_t>((r5 << 3) | (r5 >> 2));
    g = static_cast<uint8_t>((g6 << 2) | (g6 >> 4));
    b = static_cast<uint8_t>((b5 << 3) | (b5 >> 2));
}

// Decodifica um sub-bloco DXT1 / S3TC de 4x4 pixels (8 bytes Big-Endian)
void DecodeCmprSubBlock(const uint8_t* blk, uint8_t* dst,
                        uint32_t texWidth, uint32_t texHeight,
                        uint32_t baseX, uint32_t baseY) {
    const uint16_t c0 = ReadBe16(blk + 0);
    const uint16_t c1 = ReadBe16(blk + 2);
    const uint32_t bits = ReadBe32(blk + 4);

    uint8_t pal[4][4];
    ExpandRgb565(c0, pal[0][0], pal[0][1], pal[0][2]);
    pal[0][3] = 255;

    ExpandRgb565(c1, pal[1][0], pal[1][1], pal[1][2]);
    pal[1][3] = 255;

    if (c0 > c1) {
        pal[2][0] = static_cast<uint8_t>((2 * pal[0][0] + pal[1][0]) / 3);
        pal[2][1] = static_cast<uint8_t>((2 * pal[0][1] + pal[1][1]) / 3);
        pal[2][2] = static_cast<uint8_t>((2 * pal[0][2] + pal[1][2]) / 3);
        pal[2][3] = 255;

        pal[3][0] = static_cast<uint8_t>((pal[0][0] + 2 * pal[1][0]) / 3);
        pal[3][1] = static_cast<uint8_t>((pal[0][1] + 2 * pal[1][1]) / 3);
        pal[3][2] = static_cast<uint8_t>((pal[0][2] + 2 * pal[1][2]) / 3);
        pal[3][3] = 255;
    } else {
        pal[2][0] = static_cast<uint8_t>((pal[0][0] + pal[1][0]) / 2);
        pal[2][1] = static_cast<uint8_t>((pal[0][1] + pal[1][1]) / 2);
        pal[2][2] = static_cast<uint8_t>((pal[0][2] + pal[1][2]) / 2);
        pal[2][3] = 255;

        pal[3][0] = 0;
        pal[3][1] = 0;
        pal[3][2] = 0;
        pal[3][3] = 0;
    }

    for (uint32_t py = 0; py < 4; ++py) {
        for (uint32_t px = 0; px < 4; ++px) {
            const uint32_t bitShift = (15u - (py * 4u + px)) * 2u;
            const uint8_t idx = static_cast<uint8_t>((bits >> bitShift) & 0x3u);

            const uint32_t x = baseX + px;
            const uint32_t y = baseY + py;
            if (x < texWidth && y < texHeight) {
                WriteRgba8(dst, texWidth, x, y,
                           pal[idx][0], pal[idx][1], pal[idx][2], pal[idx][3]);
            }
        }
    }
}

// Decodifica CMPR com untiling 8x8:
// Cada macro-bloco 8x8 (32 bytes) contem 4 sub-blocos 4x4 de 8 bytes cada.
bool DecodeCMPR(const uint8_t* src, size_t srcSize, uint8_t* dst,
                uint32_t width, uint32_t height) {
    const uint32_t blocksX = (width + 7u) / 8u;
    const uint32_t blocksY = (height + 7u) / 8u;
    const size_t expectedSize = static_cast<size_t>(blocksX) * blocksY * 32u;
    if (srcSize < expectedSize) {
        return false;
    }

    size_t offset = 0;
    for (uint32_t by = 0; by < blocksY; ++by) {
        for (uint32_t bx = 0; bx < blocksX; ++bx) {
            const uint32_t macroX = bx * 8u;
            const uint32_t macroY = by * 8u;

            for (uint32_t sub = 0; sub < 4u; ++sub) {
                if (offset + 8u > srcSize) return false;
                const uint32_t subX = macroX + ((sub & 1u) ? 4u : 0u);
                const uint32_t subY = macroY + ((sub & 2u) ? 4u : 0u);
                DecodeCmprSubBlock(src + offset, dst, width, height, subX, subY);
                offset += 8u;
            }
        }
    }
    return true;
}

std::string BuildAssetPath(const char* relativePath) {
    std::string root = (g_Config.assetsRootPath && g_Config.assetsRootPath[0] != '\0')
        ? g_Config.assetsRootPath
        : ".";

    if (!relativePath || relativePath[0] == '\0') {
        return root;
    }

    char lastChar = root.back();
    if (lastChar == '/' || lastChar == '\\') {
        return root + relativePath;
    }
    return root + "/" + relativePath;
}

} // namespace

namespace hal_tww {

bool Initialize(const Config& cfg) {
    if (g_Initialized) {
        return true;
    }

    g_Config = cfg;
    if (g_Config.width == 0) g_Config.width = 1280;
    if (g_Config.height == 0) g_Config.height = 720;

    g_Initialized = true;
    std::printf("[hal_tww] Inicializado (%ux%u, audio_stub=%s)\n",
                g_Config.width,
                g_Config.height,
                g_Config.enableAudioStub ? "true" : "false");
    return true;
}

void Shutdown() {
    if (!g_Initialized) {
        return;
    }
    g_Initialized = false;
    std::printf("[hal_tww] Finalizado\n");
}

void* AllocAligned(size_t size, size_t alignment) {
    if (size == 0) {
        return nullptr;
    }
    if (alignment < 32) {
        alignment = 32;
    }

#if defined(_WIN32)
    return _aligned_malloc(size, alignment);
#else
    void* ptr = nullptr;
    if (posix_memalign(&ptr, alignment, size) != 0) {
        return nullptr;
    }
    return ptr;
#endif
}

void FreeAligned(void* ptr) {
    if (!ptr) {
        return;
    }
#if defined(_WIN32)
    _aligned_free(ptr);
#else
    std::free(ptr);
#endif
}

bool ReadAssetFile(const char* relativePath, uint8_t** outData, size_t* outSize) {
    if (!g_Initialized || !relativePath || !outData || !outSize) {
        return false;
    }

    *outData = nullptr;
    *outSize = 0;

    std::string fullPath = BuildAssetPath(relativePath);
    std::FILE* fp = std::fopen(fullPath.c_str(), "rb");
    if (!fp) {
        std::printf("[hal_tww] Falha ao abrir asset: %s\n", fullPath.c_str());
        return false;
    }

    if (std::fseek(fp, 0, SEEK_END) != 0) {
        std::fclose(fp);
        return false;
    }

    long fileSize = std::ftell(fp);
    if (fileSize <= 0) {
        std::fclose(fp);
        return false;
    }

    std::rewind(fp);
    uint8_t* buffer = static_cast<uint8_t*>(AllocAligned(static_cast<size_t>(fileSize), 32));
    if (!buffer) {
        std::fclose(fp);
        return false;
    }

    size_t readBytes = std::fread(buffer, 1, static_cast<size_t>(fileSize), fp);
    std::fclose(fp);

    if (readBytes != static_cast<size_t>(fileSize)) {
        FreeAligned(buffer);
        return false;
    }

    *outData = buffer;
    *outSize = readBytes;
    return true;
}

void FreeAssetFile(uint8_t* data) {
    FreeAligned(data);
}

void FreeDecodedTexture(DecodedTexture& tex) {
    if (tex.rgba32Data) {
        FreeAligned(tex.rgba32Data);
        tex.rgba32Data = nullptr;
    }
    tex.rgba32Size = 0;
    tex.width = 0;
    tex.height = 0;
    tex.format = 0;
}

bool LoadAndDecodeBti(const char* relativePath, DecodedTexture& outTex) {
    FreeDecodedTexture(outTex);

    uint8_t* rawData = nullptr;
    size_t rawSize = 0;
    if (!ReadAssetFile(relativePath, &rawData, &rawSize)) {
        return false;
    }

    if (rawSize < kBtiHeaderSize) {
        std::printf("[hal_tww] BTI invalido (menor que cabecalho): %s\n", relativePath);
        FreeAssetFile(rawData);
        return false;
    }

    const uint8_t format = rawData[0x00];
    const uint16_t width = ReadBe16(rawData + 0x02);
    const uint16_t height = ReadBe16(rawData + 0x04);
    const uint32_t dataOffset = ReadBe32(rawData + 0x1C);

    if (width == 0 || height == 0 || dataOffset >= rawSize) {
        std::printf("[hal_tww] BTI com dimensoes/offset invalidos: %s (%ux%u, off=%u)\n",
                    relativePath, width, height, dataOffset);
        FreeAssetFile(rawData);
        return false;
    }

    const uint8_t* texData = rawData + dataOffset;
    const size_t texDataSize = rawSize - dataOffset;

    const size_t rgbaSize = static_cast<size_t>(width) * static_cast<size_t>(height) * 4u;
    uint8_t* rgbaBuf = static_cast<uint8_t*>(AllocAligned(rgbaSize, 32));
    if (!rgbaBuf) {
        FreeAssetFile(rawData);
        return false;
    }
    std::memset(rgbaBuf, 0, rgbaSize);

    bool ok = false;
    switch (format) {
        case kBtiFormatIA4:
            ok = DecodeIA4(texData, texDataSize, rgbaBuf, width, height);
            break;
        case kBtiFormatRGB5A3:
            ok = DecodeRGB5A3(texData, texDataSize, rgbaBuf, width, height);
            break;
        case kBtiFormatCMPR:
            ok = DecodeCMPR(texData, texDataSize, rgbaBuf, width, height);
            break;
        case kBtiFormatI4:
        case kBtiFormatI8:
        case kBtiFormatIA8:
        case kBtiFormatRGB565:
        case kBtiFormatRGBA8:
        default:
            std::printf("[hal_tww] Formato BTI ainda nao suportado (0x%X) em '%s'\n",
                        format, relativePath);
            ok = false;
            break;
    }

    FreeAssetFile(rawData);

    if (!ok) {
        FreeAligned(rgbaBuf);
        return false;
    }

    outTex.width = width;
    outTex.height = height;
    outTex.format = format;
    outTex.rgba32Data = rgbaBuf;
    outTex.rgba32Size = rgbaSize;

    std::printf("[hal_tww] BTI decodificado '%s': %ux%u fmt=0x%X (%zu bytes RGBA)\n",
                relativePath, width, height, format, rgbaSize);
    return true;
}

void PollInput(InputState& outState) {
    std::memset(&outState, 0, sizeof(outState));
}

void TickFrame(float deltaSeconds) {
    if (!g_Initialized) {
        return;
    }
    (void)deltaSeconds;

    InputState input{};
    PollInput(input);
}

} // namespace hal_tww