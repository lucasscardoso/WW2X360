#pragma once

#include <cstddef>
#include <cstdint>

namespace hal_tww {

struct Config {
    const char* assetsRootPath;     // Ex.: "assets/extracted" ou "game:\\assets" no X360
    const char* twwRefSourceDir;    // Ex.: "C:/ww2x360/tww" (apenas referencia em build/ferramentas)
    uint32_t width;                 // 1280
    uint32_t height;                // 720
    bool enableAudioStub;           // true no inicio para evitar bloqueio de DSP/AX
};

struct InputState {
    float leftStickX;
    float leftStickY;
    float rightStickX;
    float rightStickY;
    uint32_t buttons;
};

struct DecodedTexture {
    uint32_t width;
    uint32_t height;
    uint8_t format;       // Formato BTI do GameCube (ex.: IA4, RGB5A3, CMPR)
    uint8_t* rgba32Data;  // Buffer RGBA8888 (4 bytes por pixel) alinhado em 32 bytes
    size_t rgba32Size;
};

// Inicializa subsistemas da HAL na ordem segura para uma build minimamente jogavel
bool Initialize(const Config& cfg);

// Libera recursos na ordem inversa
void Shutdown();

// Alocacao alinhada (32 bytes padrao / 128 bytes para buffers vetoriais/DMA)
void* AllocAligned(size_t size, size_t alignment = 32);
void FreeAligned(void* ptr);

// Leitura de arquivo a partir da raiz de assets extraidos (inclui arquivos PT-BR)
bool ReadAssetFile(const char* relativePath, uint8_t** outData, size_t* outSize);
void FreeAssetFile(uint8_t* data);

// Carrega um arquivo .bti e decodifica para RGBA8888 alinhado em 32 bytes
bool LoadAndDecodeBti(const char* relativePath, DecodedTexture& outTex);
void FreeDecodedTexture(DecodedTexture& tex);

// Atualizacao de entrada (XInput / fallback de teclado no PC)
void PollInput(InputState& outState);

// Executa um passo do loop principal (stub inicial ate conectar o loop do tww)
void TickFrame(float deltaSeconds);

} // namespace hal_tww