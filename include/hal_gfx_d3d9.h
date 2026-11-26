#pragma once
#include <cstdint>

#if defined(_WIN32) || defined(_XBOX)
#include <d3d9.h>
#endif

namespace hal::gfx {

struct Config {
    uint32_t width  = 1280;
    uint32_t height = 720;
    bool     vsync  = true;
};

bool init(const Config& cfg, void* window_or_hwnd = nullptr);
void begin_frame(uint32_t clear_argb = 0xFF1A2438);
void end_frame();
void shutdown();

#if defined(_WIN32) || defined(_XBOX)
IDirect3DDevice9* get_device();
#endif

} // namespace hal::gfx