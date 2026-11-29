#include "tww_j3d2.h"
#include "hal_tww_bridge.h"

#include <cstdio>
#include <cstring>
#include <new>

namespace {

uint16_t Be16(const uint8_t* p) {
    return static_cast<uint16_t>((static_cast<uint16_t>(p[0]) << 8) |
                                  static_cast<uint16_t>(p[1]));
}

uint32_t Be32(const uint8_t* p) {
    return (static_cast<uint32_t>(p[0]) << 24) |
           (static_cast<uint32_t>(p[1]) << 16) |
           (static_cast<uint32_t>(p[2]) << 8)  |
            static_cast<uint32_t>(p[3]);
}

size_t EstimateTextureDataSize(uint8_t fmt, uint16_t w, uint16_t h) {
    const size_t pw = static_cast<size_t>(w);
    const size_t ph = static_cast<size_t>(h);
    switch (fmt) {
        case 0x0: // I4
        case 0x1: // I8
        case 0x2: // IA4
        case 0x3: // IA8
            return pw * ph;
        case 0x4: // RGB565
        case 0x5: // RGB5A3
            return pw * ph * 2u;
        case 0x6: // RGBA32
            return pw * ph * 4u;
        case 0xE: { // CMPR (blocos 4x4 de 8 bytes)
            const size_t bw = (pw + 3u) / 4u;
            const size_t bh = (ph + 3u) / 4u;
            return bw * bh * 8u;
        }
        default:
            return pw * ph;
    }
}

} // namespace

namespace hal_tww {

void FreeJ3d2(J3d2ModelView& model) {
    if (model.textures) {
        delete[] model.textures;
        model.textures = nullptr;
    }
    model.bytes = nullptr;
    model.size = 0;
    model.textureCount = 0;
}

bool ParseJ3d2(const uint8_t* data, size_t size, J3d2ModelView& outModel) {
    FreeJ3d2(outModel);

    if (!data || size < 0x20) {
        return false;
    }
    if (data[0] != 'J' || data[1] != '3' || data[2] != 'D' || data[3] != '2') {
        std::printf("[j3d2] Assinatura J3D2 invalida\n");
        return false;
    }

    const uint32_t blockCount = Be32(data + 0x0C);
    size_t pos = 0x20;
    const uint8_t* tex1Block = nullptr;
    size_t tex1Size = 0;

    std::printf("[j3d2] Blocos encontrados (%u):\n", blockCount);
    for (uint32_t b = 0; b < blockCount; ++b) {
        if (pos + 8 > size) {
            break;
        }
        char tag[5] = {
            static_cast<char>(data[pos + 0]),
            static_cast<char>(data[pos + 1]),
            static_cast<char>(data[pos + 2]),
            static_cast<char>(data[pos + 3]),
            '\0'
        };
        const uint32_t bSize = Be32(data + pos + 4);
        if (bSize < 8 || pos + bSize > size) {
            std::printf("  - %s: tamanho invalido (%u)\n", tag, bSize);
            break;
        }
        std::printf("  - %s @ 0x%zx (%u bytes)\n", tag, pos, bSize);

        if (std::strcmp(tag, "TEX1") == 0) {
            tex1Block = data + pos;
            tex1Size = bSize;
        }
        pos += bSize;
    }

    outModel.bytes = data;
    outModel.size = size;

    if (!tex1Block || tex1Size < 0x14) {
        std::printf("[j3d2] Bloco TEX1 ausente ou vazio\n");
        return true;
    }

    const uint16_t texCount = Be16(tex1Block + 0x08);
    const uint32_t texHeaderOff = Be32(tex1Block + 0x0C);
    const uint32_t strTableOff = Be32(tex1Block + 0x10);

    std::printf("[j3d2] TEX1 debug: texCount=%u texHeaderOff=0x%x strTableOff=0x%x tex1Size=%zu\n",
                texCount, texHeaderOff, strTableOff, tex1Size);

    if (texCount == 0) {
        std::printf("[j3d2] TEX1 sem texturas\n");
        return true;
    }

    if (static_cast<size_t>(texHeaderOff) + static_cast<size_t>(texCount) * 0x20u > tex1Size) {
        std::printf("[j3d2] TEX1 headers fora de tex1Size (texHeaderOff + %u*0x20 = 0x%zx vs tex1Size=0x%zx)\n",
                    texCount,
                    static_cast<size_t>(texHeaderOff) + static_cast<size_t>(texCount) * 0x20u,
                    tex1Size);
        return true;
    }

    J3d2TextureInfo* arr = new (std::nothrow) J3d2TextureInfo[texCount];
    if (!arr) {
        return false;
    }

    size_t validCount = 0;
    const size_t tex1OffsetInFile = static_cast<size_t>(tex1Block - data);

    for (uint16_t i = 0; i < texCount; ++i) {
        const uint8_t* th = tex1Block + texHeaderOff + static_cast<size_t>(i) * 0x20u;
        const uint8_t fmt = th[0x00];
        const uint16_t w = Be16(th + 0x02);
        const uint16_t h = Be16(th + 0x04);
        const int32_t relDataOff = static_cast<int32_t>(Be32(th + 0x1C));

        const int64_t absFromHeader = static_cast<int64_t>(th - data) + static_cast<int64_t>(relDataOff);
        const int64_t absFromTex1   = static_cast<int64_t>(tex1OffsetInFile) + static_cast<int64_t>(relDataOff);
        const size_t imgSize = EstimateTextureDataSize(fmt, w, h);

        int64_t chosenAbs = -1;
        if (w > 0 && h > 0 && imgSize > 0) {
            if (absFromHeader >= 0 && static_cast<size_t>(absFromHeader) + imgSize <= size) {
                chosenAbs = absFromHeader;
            } else if (absFromTex1 >= 0 && static_cast<size_t>(absFromTex1) + imgSize <= size) {
                chosenAbs = absFromTex1;
            }
        }

        std::printf("  [TEX1 raw #%u] fmt=0x%X %ux%u relOff=0x%x absHdr=0x%llx absTex1=0x%llx estImg=%zu -> chosen=0x%llx\n",
                    i, fmt, w, h, static_cast<unsigned>(relDataOff),
                    static_cast<long long>(absFromHeader),
                    static_cast<long long>(absFromTex1),
                    imgSize,
                    static_cast<long long>(chosenAbs));

        if (chosenAbs >= 0) {
            arr[validCount].index = i;
            arr[validCount].format = fmt;
            arr[validCount].width = w;
            arr[validCount].height = h;
            arr[validCount].btiImageSize = imgSize;
            arr[validCount].headerPtr = th;
            arr[validCount].dataPtr = data + static_cast<size_t>(chosenAbs);
            ++validCount;
        }
    }

    outModel.textures = arr;
    outModel.textureCount = validCount;
    std::printf("[j3d2] TEX1: %zu texturas validas de %u\n", validCount, texCount);
    return true;
}

bool BuildStandaloneBtiFromJ3d2Texture(const J3d2TextureInfo& texInfo,
                                      uint8_t** outBtiBytes,
                                      size_t* outBtiSize) {
    *outBtiBytes = nullptr;
    *outBtiSize = 0;

    if (!texInfo.headerPtr || !texInfo.dataPtr || texInfo.btiImageSize == 0) {
        return false;
    }

    const size_t totalSize = 0x20u + texInfo.btiImageSize;
    uint8_t* buf = static_cast<uint8_t*>(AllocAligned(totalSize, 32));
    if (!buf) {
        return false;
    }

    std::memcpy(buf, texInfo.headerPtr, 0x20u);
    std::memcpy(buf + 0x20u, texInfo.dataPtr, texInfo.btiImageSize);

    *outBtiBytes = buf;
    *outBtiSize = totalSize;
    return true;
}

} // namespace hal_tww