#include "hal_tww_bridge.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

// Seus cabecalhos existentes da HAL
// #include "hal_mem.h"
// #include "hal_fs.h"
// #include "hal_gfx_d3d9.h"
// #include "tww_bti.h"

namespace {

hal_tww::Config g_Config{};
bool g_Initialized = false;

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

    // 1. Inicializar memoria e pools alinhados (32 / 128 bytes)
    // 2. Inicializar sistema de arquivos apontando para a pasta de assets extraidos
    // 3. Manter audio em stub silencioso enquanto o loop e o renderer estabilizam
    // 4. Inicializar janela e contexto grafico (Direct3D 9 em 1280x720)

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

    // Encerrar renderer, subsistemas e liberar memoria na ordem inversa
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

void PollInput(InputState& outState) {
    std::memset(&outState, 0, sizeof(outState));
    // Conectar aqui a leitura XInputGetState (Xbox 360 / Xenia) ou mapeamento de teste no PC
}

void TickFrame(float deltaSeconds) {
    if (!g_Initialized) {
        return;
    }
    (void)deltaSeconds;

    InputState input{};
    PollInput(input);

    // Proximo passo incremental:
    // - Ler pacotes .arc / texturas .bti (IA4, CMPR com untiling 8x8, RGB5A3)
    // - Conectar estruturas selecionadas de zeldaret/tww sem puxar o jogo inteiro de uma vez
    // - Renderizar cena 3D basica via Direct3D 9
}

} // namespace hal_tww