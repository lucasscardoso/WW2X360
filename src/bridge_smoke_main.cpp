#include "hal_tww_bridge.h"

#include <cstdio>

int main(int argc, char** argv) {
    const char* assetsRoot = (argc > 1) ? argv[1] : "assets_local";
    const char* testFile   = (argc > 2) ? argv[2] : "pn_19.bti";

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

    uint8_t* data = nullptr;
    size_t size = 0;
    if (hal_tww::ReadAssetFile(testFile, &data, &size)) {
        std::printf("[smoke] Arquivo '%s' carregado com %zu bytes\n", testFile, size);
        hal_tww::FreeAssetFile(data);
    } else {
        std::printf("[smoke] Aviso: nao foi possivel ler '%s' em '%s'\n", testFile, assetsRoot);
    }

    for (int i = 0; i < 3; ++i) {
        hal_tww::TickFrame(1.0f / 60.0f);
    }

    hal_tww::Shutdown();
    return 0;
}