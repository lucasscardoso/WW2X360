#if defined(_WIN32) && !defined(_XBOX)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <XInput.h>
#endif

#include "hal_input.h"

#if defined(_WIN32) || defined(_XBOX)
#include <XInput.h>
#endif

namespace hal::input {

namespace {
    float norm_stick(int16_t v) {
        const float deadzone = 7849.0f;
        float fv = static_cast<float>(v);
        if (fv > -deadzone && fv < deadzone) return 0.0f;
        float sign = (fv >= 0.0f) ? 1.0f : -1.0f;
        float mag = (fv < 0.0f ? -fv : fv) - deadzone;
        float denom = 32767.0f - deadzone;
        float res = (mag / denom) * sign;
        if (res > 1.0f) res = 1.0f;
        if (res < -1.0f) res = -1.0f;
        return res;
    }
} // namespace

void poll(uint32_t user_index, PadState& out_state) {
    out_state = PadState{};
#if defined(_WIN32) || defined(_XBOX)
    XINPUT_STATE state{};
    if (XInputGetState(user_index, &state) == ERROR_SUCCESS) {
        out_state.connected = true;
        out_state.buttons = state.Gamepad.wButtons;
        out_state.lx = norm_stick(state.Gamepad.sThumbLX);
        out_state.ly = norm_stick(state.Gamepad.sThumbLY);
        out_state.rx = norm_stick(state.Gamepad.sThumbRX);
        out_state.ry = norm_stick(state.Gamepad.sThumbRY);
        out_state.lt = static_cast<float>(state.Gamepad.bLeftTrigger) / 255.0f;
        out_state.rt = static_cast<float>(state.Gamepad.bRightTrigger) / 255.0f;
    }
#else
    (void)user_index;
#endif
}

} // namespace hal::input