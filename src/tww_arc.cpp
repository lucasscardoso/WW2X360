// src/tww_arc.cpp
#include "tww_arc.h"
#include "hal_tww_bridge.h"

#include <cstdio>
#include <cstring>
#include <new>

namespace {

uint32_t Be24(const uint8_t* p) {
    return (static_cast<uint32_t>(p[0]) << 16) |
           (static_cast<uint32_t>(p[1]) << 8)  |
            static_cast<uint32_t>(p[2]);
}

uint32_t Be32(const uint8_t* p) {
    return (static_cast<uint32_t>(p[0]) << 24) |
           (static_cast<uint32_t>(p[1]) << 16) |
           (static_cast<uint32_t>(p[2]) << 8)  |
            static_cast<uint32_t>(p[3]);
}

bool IsYaz0(const uint8_t* data, size_t size) {
    return size >= 16 &&
           data[0] == 'Y' && data[1] == 'a' && data[2] == 'z' && data[3] == '0';
}

bool DecompressYaz0(const uint8_t* src, size_t srcSize,
                    uint8_t** outDst, size_t* outSize) {
    *outDst = nullptr;
    *outSize = 0;
    if (!IsYaz0(src, srcSize)) {
        return false;
    }

    const uint32_t uncompSize = Be32(src + 4);
    if (uncompSize == 0 || uncompSize > (64u * 1024u * 1024u)) {
        return false;
    }

    uint8_t* dst = static_cast<uint8_t*>(hal_tww::AllocAligned(uncompSize, 32));
    if (!dst) {
        return false;
    }

    size_t srcPos = 16;
    size_t dstPos = 0;
    uint32_t mask = 0;
    uint8_t headerByte = 0;

    while (dstPos < uncompSize) {
        if (mask == 0) {
            if (srcPos >= srcSize) {
                hal_tww::FreeAligned(dst);
                return false;
            }
            headerByte = src[srcPos++];
            mask = 0x80;
        }

        if (headerByte & mask) {
            if (srcPos >= srcSize) {
                hal_tww::FreeAligned(dst);
                return false;
            }
            dst[dstPos++] = src[srcPos++];
        } else {
            if (srcPos + 2 > srcSize) {
                hal_tww::FreeAligned(dst);
                return false;
            }
            const uint8_t b1 = src[srcPos++];
            const uint8_t b2 = src[srcPos++];

            const uint32_t dist = (((b1 & 0x0Fu) << 8) | b2) + 1u;
            uint32_t count = (b1 >> 4) & 0x0Fu;

            if (count == 0) {
                if (srcPos >= srcSize) {
                    hal_tww::FreeAligned(dst);
                    return false;
                }
                count = static_cast<uint32_t>(src[srcPos++]) + 0x12u;
            } else {
                count += 2u;
            }

            if (dist > dstPos || dstPos + count > uncompSize) {
                hal_tww::FreeAligned(dst);
                return false;
            }

            for (uint32_t i = 0; i < count; ++i) {
                dst[dstPos] = dst[dstPos - dist];
                ++dstPos;
            }
        }

        mask >>= 1;
    }

    *outDst = dst;
    *outSize = uncompSize;
    return true;
}

bool IsRarc(const uint8_t* data, size_t size) {
    return size >= 0x40 &&
           data[0] == 'R' && data[1] == 'A' && data[2] == 'R' && data[3] == 'C';
}

} // namespace

namespace hal_tww {

void FreeArcFile(ArcArchive& arc) {
    if (arc.entries) {
        delete[] arc.entries;
        arc.entries = nullptr;
    }
    if (arc.rawBytes) {
        FreeAligned(arc.rawBytes);
        arc.rawBytes = nullptr;
    }
    arc.rawSize = 0;
    arc.rarcBase = nullptr;
    arc.stringTable = nullptr;
    arc.stringTableSize = 0;
    arc.dataBaseOffset = 0;
    arc.entryCount = 0;
}

bool LoadArcFile(const char* relativePath, ArcArchive& outArc) {
    FreeArcFile(outArc);

    uint8_t* fileBytes = nullptr;
    size_t fileSize = 0;
    if (!ReadAssetFile(relativePath, &fileBytes, &fileSize)) {
        return false;
    }

    if (IsYaz0(fileBytes, fileSize)) {
        uint8_t* uncomp = nullptr;
        size_t uncompSize = 0;
        if (!DecompressYaz0(fileBytes, fileSize, &uncomp, &uncompSize)) {
            std::printf("[arc] Falha ao descomprimir Yaz0 em '%s'\n", relativePath);
            FreeAssetFile(fileBytes);
            return false;
        }
        FreeAssetFile(fileBytes);
        outArc.rawBytes = uncomp;
        outArc.rawSize = uncompSize;
    } else {
        outArc.rawBytes = fileBytes;
        outArc.rawSize = fileSize;
    }

    if (!IsRarc(outArc.rawBytes, outArc.rawSize)) {
        std::printf("[arc] Conteudo nao e RARC valido em '%s'\n", relativePath);
        FreeArcFile(outArc);
        return false;
    }

    const uint32_t headerSize      = Be32(outArc.rawBytes + 0x08);
    const uint32_t dataOffsetRel   = Be32(outArc.rawBytes + 0x0C);
    const uint32_t numEntries      = Be32(outArc.rawBytes + 0x28);
    const uint32_t entryOffset     = Be32(outArc.rawBytes + 0x2C);
    const uint32_t strTableSize    = Be32(outArc.rawBytes + 0x30);
    const uint32_t strTableOffset  = Be32(outArc.rawBytes + 0x34);

    const size_t absEntryOff = static_cast<size_t>(headerSize) + entryOffset;
    const size_t absStrOff   = static_cast<size_t>(headerSize) + strTableOffset;
    const size_t absDataOff  = static_cast<size_t>(headerSize) + dataOffsetRel;

    if (absEntryOff + static_cast<size_t>(numEntries) * 20u > outArc.rawSize ||
        absStrOff + strTableSize > outArc.rawSize ||
        absDataOff > outArc.rawSize) {
        std::printf("[arc] Offsets RARC fora dos limites em '%s' (size=%zu, entry=0x%zx, str=0x%zx, data=0x%zx)\n",
                    relativePath, outArc.rawSize, absEntryOff, absStrOff, absDataOff);
        FreeArcFile(outArc);
        return false;
    }

    ArcEntryInfo* list = new (std::nothrow) ArcEntryInfo[numEntries];
    if (!list) {
        FreeArcFile(outArc);
        return false;
    }

    const char* strTab = reinterpret_cast<const char*>(outArc.rawBytes + absStrOff);
    const uint8_t* entryTab = outArc.rawBytes + absEntryOff;

    for (uint32_t i = 0; i < numEntries; ++i) {
        const uint8_t* e = entryTab + static_cast<size_t>(i) * 20u;
        const uint8_t flags = e[0x04];
        const uint32_t nameOff = Be24(e + 0x05);
        const uint32_t offOrIdx = Be32(e + 0x08);
        const uint32_t sz = Be32(e + 0x0C);

        const char* namePtr = (nameOff < strTableSize) ? (strTab + nameOff) : "<invalid>";
        list[i].name = namePtr;
        list[i].isDirectory = (flags & 0x02u) != 0;
        list[i].size = (list[i].isDirectory) ? 0 : sz;
        list[i].dataOffsetInRarc = (list[i].isDirectory) ? 0 : (absDataOff + offOrIdx);
    }

    outArc.rarcBase = outArc.rawBytes;
    outArc.stringTable = strTab;
    outArc.stringTableSize = strTableSize;
    outArc.dataBaseOffset = absDataOff;
    outArc.entries = list;
    outArc.entryCount = numEntries;

    std::printf("[arc] Carregado '%s': %zu bytes RARC, %zu entradas\n",
                relativePath, outArc.rawSize, outArc.entryCount);
    return true;
}

const ArcEntryInfo* FindArcEntry(const ArcArchive& arc, const char* targetName) {
    if (!arc.entries || !targetName) {
        return nullptr;
    }
    for (size_t i = 0; i < arc.entryCount; ++i) {
        if (!arc.entries[i].isDirectory &&
            std::strcmp(arc.entries[i].name, targetName) == 0) {
            return &arc.entries[i];
        }
    }
    return nullptr;
}

bool CopyArcEntryData(const ArcArchive& arc, const ArcEntryInfo& entry,
                      uint8_t** outData, size_t* outSize) {
    *outData = nullptr;
    *outSize = 0;
    if (!arc.rawBytes || entry.isDirectory || entry.size == 0) {
        return false;
    }
    if (entry.dataOffsetInRarc + entry.size > arc.rawSize) {
        return false;
    }

    uint8_t* buf = static_cast<uint8_t*>(AllocAligned(entry.size, 32));
    if (!buf) {
        return false;
    }
    std::memcpy(buf, arc.rawBytes + entry.dataOffsetInRarc, entry.size);
    *outData = buf;
    *outSize = entry.size;
    return true;
}

} // namespace hal_tww