#include "hal_tww_bridge.h"

#include <cstdio>
#include <cstring>

namespace {

bool HasBtiExtension(const char* path) {
    if (!path) {
        return false;
    }
    const char* dot = std::strrchr(path, '.');
    if (!dot) {
        return false;
    }
    return std::strcmp(dot, ".bti") == 0 || std::strcmp(dot, ".BTI") == 0;
}

} // namespace

int main(int argc, char** argv) {
    const char* assetsRoot = (argc > 1) ? argv[1] : "/c/ww2x360/gcm_extract";
    const char* testFile   = (argc > 2) ? argv[2] : "Audiores/Banks/Jaboo_0.aw";

    hal_tww::Config cfg{};
    cfg.assetsRootPath  = assetsRoot;
    cfg.twwRefSourceDir = "C:/ww2x360/tww";
    cfg.width           = 1280;
    cfg.height          = 720;
    cfg.enableAudioStub = true;

    if (!hal_tww::Initialize(cfg)) {
        std::printf("[smoke] Falha ao inicializar hal_tww\n");
        return 1;
    }

    if (HasBtiExtension(testFile)) {
        hal_tww::DecodedTexture tex{};
        if (hal_tww::LoadAndDecodeBti(testFile, tex)) {
            std::printf("[smoke] BTI '%s' decodificado: %ux%u fmt=0x%X (%zu bytes RGBA)\n",
                        testFile, tex.width, tex.height, tex.format, tex.rgba32Size);
            hal_tww::FreeDecodedTexture(tex);
        } else {
            std::printf("[smoke] Aviso: falha ao carregar/decodificar BTI '%s' em '%s'\n",
                        testFile, assetsRoot);
        }
    } else {
        uint8_t* data = nullptr;
        size_t size = 0;
        if (hal_tww::ReadAssetFile(testFile, &data, &size)) {
            std::printf("[smoke] Arquivo '%s' carregado com %zu bytes\n", testFile, size);
            hal_tww::FreeAssetFile(data);
        } else {
            std::printf("[smoke] Aviso: nao foi possivel ler '%s' em '%s'\n", testFile, assetsRoot);
        }
    }

    for (int i = 0; i < 3; ++i) {
        hal_tww::TickFrame(1.0f / 60.0f);
    }

    hal_tww::Shutdown();
    return 0;
}