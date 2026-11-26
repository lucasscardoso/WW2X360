#pragma once
#include <cstdint>

namespace hal::input {
    struct PadState {
        bool connected = false;
        uint16_t buttons = 0;
        float lx = 0.0f;
        float ly = 0.0f;
        float rx = 0.0f;
        float ry = 0.0f;
        float lt = 0.0f;
        float rt = 0.0f;
    };

    void poll(uint32_t user_index, PadState& out_state);
}