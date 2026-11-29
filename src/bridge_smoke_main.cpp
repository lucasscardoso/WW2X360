#include "hal_tww_bridge.h"
#include "tww_arc.h"
#include "tww_j3d2.h"

#include <cstdio>
#include <cstring>

namespace {

bool EndsWithIgnoreCase(const char* str, const char* suffix) {
    if (!str || !suffix) {
        return false;
    }
    const size_t strLen = std::strlen(str);
    const size_t sufLen = std::strlen(suffix);
    if (sufLen > strLen) {
        return false;
    }
    const char* tail = str + (strLen - sufLen);
    for (size_t i = 0; i < sufLen; ++i) {
        char a = tail[i];
        char b = suffix[i];
        if (a >= 'A' && a <= 'Z') a = static_cast<char>(a - 'A' + 'a');
        if (b >= 'A' && b <= 'Z') b = static_cast<char>(b - 'A' + 'a');
        if (a != b) {
            return false;
        }
    }
    return true;
}

bool IsDotOrDotDot(const char* name) {
    if (!name) {
        return true;
    }
    return std::strcmp(name, ".") == 0 || std::strcmp(name, "..") == 0;
}

} // namespace

int main(int argc, char** argv) {
    const char* assetsRoot = (argc > 1) ? argv[1] : "/c/ww2x360/gcm_extract";
    const char* arcPath    = (argc > 2) ? argv[2] : "res/Stage/sea/Room14.arc";
    const char* wantedName = (argc > 3) ? argv[3] : nullptr;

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

    hal_tww::ArcArchive arc{};
    if (!hal_tww::LoadArcFile(arcPath, arc)) {
        std::printf("[smoke] Falha ao carregar ARC '%s'\n", arcPath);
        hal_tww::Shutdown();
        return 1;
    }

    const hal_tww::ArcEntryInfo* chosen = nullptr;
    size_t fileCount = 0;

    for (size_t i = 0; i < arc.entryCount; ++i) {
        const hal_tww::ArcEntryInfo& e = arc.entries[i];
        if (e.isDirectory || IsDotOrDotDot(e.name)) {
            continue;
        }
        ++fileCount;
        std::printf("[arc-entry #%zu] nome='%s' tamanho=%zu offset=0x%zx\n",
                    fileCount, e.name, e.size, e.dataOffsetInRarc);

        if (wantedName && std::strcmp(e.name, wantedName) == 0) {
            chosen = &e;
        } else if (!wantedName && !chosen && EndsWithIgnoreCase(e.name, ".bti")) {
            chosen = &e;
        }
    }

    if (!chosen) {
        for (size_t i = 0; i < arc.entryCount; ++i) {
            const hal_tww::ArcEntryInfo& e = arc.entries[i];
            if (!e.isDirectory && !IsDotOrDotDot(e.name) && e.size > 0) {
                chosen = &e;
                break;
            }
        }
    }

    if (chosen) {
        uint8_t* extracted = nullptr;
        size_t extractedSize = 0;
        if (hal_tww::CopyArcEntryData(arc, *chosen, &extracted, &extractedSize)) {
            std::printf("[smoke] Extraido '%s' (%zu bytes) -> primeiros 4 bytes: %02X %02X %02X %02X\n",
                        chosen->name,
                        extractedSize,
                        extractedSize > 0 ? extracted[0] : 0,
                        extractedSize > 1 ? extracted[1] : 0,
                        extractedSize > 2 ? extracted[2] : 0,
                        extractedSize > 3 ? extracted[3] : 0);

            if (extractedSize >= 4 &&
                extracted[0] == 'J' && extracted[1] == '3' &&
                extracted[2] == 'D' && extracted[3] == '2') {
                hal_tww::J3d2ModelView model{};
                if (hal_tww::ParseJ3d2(extracted, extractedSize, model)) {
                    for (size_t t = 0; t < model.textureCount; ++t) {
                        const hal_tww::J3d2TextureInfo& ti = model.textures[t];
                        std::printf("  [TEX1 #%zu] idx=%u fmt=0x%X %ux%u imgBytes=%zu\n",
                                    t, ti.index, ti.format, ti.width, ti.height, ti.btiImageSize);
                    }
                    std::printf("[smoke] Abrindo visualizador D3D9 (%dx%d)...\n", cfg.width, cfg.height);
                    const bool okViewer = hal_tww::RunD3d9Tex1Viewer(model, cfg.width, cfg.height);
                    std::printf("[smoke] RunD3d9Tex1Viewer finalizou: %s\n", okViewer ? "ok" : "falhou");
                    hal_tww::FreeJ3d2(model);
                }
            }

            hal_tww::FreeAligned(extracted);
        } else {
            std::printf("[smoke] Falha ao extrair entrada '%s'\n", chosen->name);
        }
    } else {
        std::printf("[smoke] Nenhuma entrada extraivel encontrada em '%s'\n", arcPath);
    }

    hal_tww::FreeArcFile(arc);
    hal_tww::Shutdown();
    return 0;
}