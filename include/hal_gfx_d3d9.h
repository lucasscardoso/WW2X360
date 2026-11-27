#pragma once
#include <cstdint>

namespace hal::gfx {

struct Config {
    int width     = 1280;
    int height    = 720;
    bool windowed = true;
};

struct Texture2D {
    void* native_ptr = nullptr;
    int width = 0;
    int height = 0;
};

bool init(const Config& cfg, void* window_handle);
void shutdown();
void begin_frame(uint32_t clear_color);
void end_frame();

Texture2D create_texture_rgba8(int width, int height, const uint8_t* rgba_data);
void destroy_texture(Texture2D& tex);
void draw_quad_2d(const Texture2D& tex, float x, float y, float w, float h);

} // namespace hal::gfx