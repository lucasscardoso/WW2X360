#pragma once

#include <cstddef>
#include <cstdint>

namespace hal_tww {

struct PadState {
    uint32_t buttons = 0;
    float stickX = 0.0f;
    float stickY = 0.0f;
    float cStickX = 0.0f;
    float cStickY = 0.0f;
    float triggerL = 0.0f;
    float triggerR = 0.0f;
};

struct BootContext {
    const char* assetsRoot = nullptr;
    const char* twwRefSourceDir = nullptr;
    int width = 1280;
    int height = 720;
    bool audioStub = true;
};

// Ciclo de vida do boot inicial da HAL
bool HalBootInit(const BootContext& ctx);
void HalBootShutdown();

// Sistema de ficheiros (camada DVD* -> assets extraidos)
bool HalFileExists(const char* relativePath);
bool HalReadFileAligned(const char* relativePath, uint8_t** outData, size_t* outSize, size_t alignBytes = 32);
void HalFreeFileBuffer(uint8_t* ptr);

// Controlos (camada PAD* -> estado limpo / futura ligacao XInput / teclado)
void HalPadPoll(PadState& outState);

// Memoria (camada OSAlloc / JKRHeap -> alinhamento 32/128 bytes, Big-Endian nos dados do jogo)
void* HalAlloc(size_t size, size_t alignBytes = 32);
void HalFree(void* ptr);

// Audio (stub silencioso AX / DSP para evitar bloqueio no boot/loops)
void HalAudioInitStub();
void HalAudioTickStub();
void HalAudioShutdownStub();

} // namespace hal_tww