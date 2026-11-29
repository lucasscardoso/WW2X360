// include/tww_arc.h
#pragma once

#include <cstddef>
#include <cstdint>

namespace hal_tww {

struct ArcEntryInfo {
    const char* name;
    bool isDirectory;
    size_t size;
    size_t dataOffsetInRarc;
};

struct ArcArchive {
    uint8_t* rawBytes = nullptr;      // Buffer RARC (descomprimido se era Yaz0)
    size_t rawSize = 0;
    const uint8_t* rarcBase = nullptr;
    const char* stringTable = nullptr;
    size_t stringTableSize = 0;
    size_t dataBaseOffset = 0;

    const ArcEntryInfo* entries = nullptr;
    size_t entryCount = 0;
};

bool LoadArcFile(const char* relativePath, ArcArchive& outArc);
void FreeArcFile(ArcArchive& arc);

const ArcEntryInfo* FindArcEntry(const ArcArchive& arc, const char* targetName);
bool CopyArcEntryData(const ArcArchive& arc, const ArcEntryInfo& entry,
                      uint8_t** outData, size_t* outSize);

} // namespace hal_tww