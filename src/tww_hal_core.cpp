#include "tww_hal_core.h"
#include "hal_tww_bridge.h"

#include <cstdio>
#include <cstring>

namespace {

bool g_bootReady = false;
hal_tww::BootContext g_ctx{};

} // namespace

namespace hal_tww {

bool HalBootInit(const BootContext& ctx) {
    Config cfg{};
    cfg.assetsRootPath  = ctx.assetsRoot ? ctx.assetsRoot : "C:/ww2x360/gcm_extract";
    cfg.twwRefSourceDir = ctx.twwRefSourceDir ? ctx.twwRefSourceDir : "C:/ww2x360/tww";
    cfg.width           = ctx.width > 0 ? ctx.width : 1280;
    cfg.height          = ctx.height > 0 ? ctx.height : 720;
    cfg.enableAudioStub = ctx.audioStub;

    if (!Initialize(cfg)) {
        std::printf("[hal_core] Falha ao inicializar hal_tww\n");
        return false;
    }

    g_ctx = ctx;
    g_ctx.assetsRoot = cfg.assetsRootPath;
    g_ctx.twwRefSourceDir = cfg.twwRefSourceDir;
    g_ctx.width = cfg.width;
    g_ctx.height = cfg.height;
    g_ctx.audioStub = cfg.enableAudioStub;
    g_bootReady = true;

    if (g_ctx.audioStub) {
        HalAudioInitStub();
    }

    std::printf("[hal_core] Boot HAL pronto (assets='%s', ref='%s', %dx%d)\n",
                g_ctx.assetsRoot, g_ctx.twwRefSourceDir, g_ctx.width, g_ctx.height);
    return true;
}

void HalBootShutdown() {
    if (!g_bootReady) {
        return;
    }
    HalAudioShutdownStub();
    Shutdown();
    g_bootReady = false;
    std::printf("[hal_core] Boot HAL encerrado\n");
}

bool HalFileExists(const char* relativePath) {
    if (!g_bootReady || !relativePath || relativePath[0] == '\0') {
        return false;
    }
    uint8_t* buf = nullptr;
    size_t sz = 0;
    if (!ReadAssetFile(relativePath, &buf, &sz)) {
        return false;
    }
    FreeAligned(buf);
    return true;
}

bool HalReadFileAligned(const char* relativePath, uint8_t** outData, size_t* outSize, size_t alignBytes) {
    if (outData) *outData = nullptr;
    if (outSize) *outSize = 0;
    if (!g_bootReady || !relativePath || !outData || !outSize) {
        return false;
    }

    uint8_t* raw = nullptr;
    size_t rawSize = 0;
    if (!ReadAssetFile(relativePath, &raw, &rawSize)) {
        return false;
    }

    const size_t align = (alignBytes == 128) ? 128u : 32u;
    uint8_t* aligned = static_cast<uint8_t*>(AllocAligned(rawSize > 0 ? rawSize : 1u, align));
    if (!aligned) {
        FreeAligned(raw);
        return false;
    }

    if (rawSize > 0 && raw) {
        std::memcpy(aligned, raw, rawSize);
    }
    FreeAligned(raw);

    *outData = aligned;
    *outSize = rawSize;
    return true;
}

void HalFreeFileBuffer(uint8_t* ptr) {
    if (ptr) {
        FreeAligned(ptr);
    }
}

void HalPadPoll(PadState& outState) {
    outState = PadState{};
}

void* HalAlloc(size_t size, size_t alignBytes) {
    const size_t align = (alignBytes == 128) ? 128u : 32u;
    return AllocAligned(size > 0 ? size : 1u, align);
}

void HalFree(void* ptr) {
    if (ptr) {
        FreeAligned(ptr);
    }
}

void HalAudioInitStub() {
    // Stub silencioso: evita aguardar interrupcoes DSP/AX inexistentes no boot inicial
}

void HalAudioTickStub() {
    if (g_bootReady) {
        HalAudioInitStub();
    }
}

void HalAudioShutdownStub() {
    // Stub silencioso
}

} // namespace hal_tww