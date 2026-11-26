#include "hal_mem.h"
#include "hal_fs.h"
#include "hal_input.h"
#include "hal_audio_stub.h"

#include <cstdio>
#include <vector>

int main() {
    std::printf("=== TWW Xbox 360 Port - Build 0.1 (Boot + Asset Base) ===\n");

    hal::audio::init_stub();

    // Teste rápido de alocação alinhada de 128 bytes
    void* test_block = hal::mem::alloc_aligned(1024, 128);
    if (test_block) {
        std::printf("[BOOT] Bloco alinhado alocado em %p\n", test_block);
        hal::mem::free_aligned(test_block);
    }

    // Teste de leitura de arquivo extraído (ex.: opening.bnr ou arquivo em res)
    std::vector<uint8_t> sample;
    if (hal::fs::read_all_bytes_aligned("opening.bnr", sample, 128)) {
        std::printf("[BOOT] opening.bnr carregado (%zu bytes), magic=%.4s\n",
                    sample.size(),
                    sample.size() >= 4 ? reinterpret_cast<const char*>(sample.data()) : "????");
    }

    // Loop base de inspeção de controle
    for (int frame = 0; frame < 5; ++frame) {
        hal::input::PadState pad{};
        hal::input::poll(0, pad);
        hal::audio::update_stub(1.0f / 30.0f);
        std::printf("[FRAME %d] Pad conectado=%d LX=%.2f LY=%.2f\n",
                    frame, pad.connected ? 1 : 0, pad.lx, pad.ly);
    }

    hal::audio::shutdown_stub();
    return 0;
}