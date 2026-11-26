#include "hal_audio_stub.h"
#include <cstdio>

namespace hal::audio {

void init_stub() {
    std::printf("[HAL][AUDIO] Stub silencioso inicializado (sem bloqueio de DSP/AX).\n");
}

void update_stub(float dt_seconds) {
    (void)dt_seconds;
    // Stub intencionalmente não-bloqueante para o Build 0.1
}

void shutdown_stub() {
    std::printf("[HAL][AUDIO] Stub encerrado.\n");
}

} // namespace hal::audio