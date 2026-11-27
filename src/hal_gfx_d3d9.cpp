#if defined(_WIN32) && !defined(_XBOX)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <d3d9.h>
#include <cstdio>
#include <cstring>
#include "hal_gfx_d3d9.h"

namespace {
IDirect3D9* g_d3d = nullptr;
IDirect3DDevice9* g_dev = nullptr;

struct QuadVertex {
    float x, y, z, rhw;
    float u, v;
};
constexpr DWORD kQuadFVF = D3DFVF_XYZRHW | D3DFVF_TEX1;
} // namespace

namespace hal::gfx {

bool init(const Config& cfg, void* window_handle) {
    if (!window_handle) return false;

    g_d3d = Direct3DCreate9(D3D_SDK_VERSION);
    if (!g_d3d) {
        std::printf("[HAL][GFX][ERR] Direct3DCreate9 falhou.\n");
        return false;
    }

    D3DPRESENT_PARAMETERS pp{};
    pp.Windowed               = cfg.windowed ? TRUE : FALSE;
    pp.SwapEffect             = D3DSWAPEFFECT_DISCARD;
    pp.BackBufferFormat       = D3DFMT_X8R8G8B8;
    pp.BackBufferWidth        = static_cast<UINT>(cfg.width);
    pp.BackBufferHeight       = static_cast<UINT>(cfg.height);
    pp.hDeviceWindow          = static_cast<HWND>(window_handle);
    pp.PresentationInterval   = D3DPRESENT_INTERVAL_ONE;

    HRESULT hr = g_d3d->CreateDevice(
        D3DADAPTER_DEFAULT,
        D3DDEVTYPE_HAL,
        static_cast<HWND>(window_handle),
        D3DCREATE_HARDWARE_VERTEXPROCESSING,
        &pp,
        &g_dev
    );

    if (FAILED(hr) || !g_dev) {
        hr = g_d3d->CreateDevice(
            D3DADAPTER_DEFAULT,
            D3DDEVTYPE_HAL,
            static_cast<HWND>(window_handle),
            D3DCREATE_SOFTWARE_VERTEXPROCESSING,
            &pp,
            &g_dev
        );
    }

    if (FAILED(hr) || !g_dev) {
        std::printf("[HAL][GFX][ERR] CreateDevice falhou (hr=0x%08lx).\n", static_cast<unsigned long>(hr));
        g_d3d->Release();
        g_d3d = nullptr;
        return false;
    }

    g_dev->SetRenderState(D3DRS_LIGHTING, FALSE);
    g_dev->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
    g_dev->SetRenderState(D3DRS_ZENABLE, FALSE);

    std::printf("[HAL][GFX] Direct3D 9 inicializado em %dx%d.\n", cfg.width, cfg.height);
    return true;
}

void shutdown() {
    if (g_dev) {
        g_dev->Release();
        g_dev = nullptr;
    }
    if (g_d3d) {
        g_d3d->Release();
        g_d3d = nullptr;
    }
    std::printf("[HAL][GFX] Direct3D 9 encerrado.\n");
}

void begin_frame(uint32_t clear_color) {
    if (!g_dev) return;
    g_dev->Clear(0, nullptr, D3DCLEAR_TARGET, static_cast<D3DCOLOR>(clear_color), 1.0f, 0);
    g_dev->BeginScene();
}

void end_frame() {
    if (!g_dev) return;
    g_dev->EndScene();
    g_dev->Present(nullptr, nullptr, nullptr, nullptr);
}

Texture2D create_texture_rgba8(int width, int height, const uint8_t* rgba_data) {
    Texture2D out{};
    if (!g_dev || !rgba_data || width <= 0 || height <= 0) return out;

    IDirect3DTexture9* d3d_tex = nullptr;
    HRESULT hr = g_dev->CreateTexture(
        static_cast<UINT>(width),
        static_cast<UINT>(height),
        1,
        0,
        D3DFMT_A8R8G8B8,
        D3DPOOL_MANAGED,
        &d3d_tex,
        nullptr
    );
    if (FAILED(hr) || !d3d_tex) return out;

    D3DLOCKED_RECT locked{};
    if (SUCCEEDED(d3d_tex->LockRect(0, &locked, nullptr, 0))) {
        uint8_t* dst_base = static_cast<uint8_t*>(locked.pBits);
        for (int y = 0; y < height; ++y) {
            const uint8_t* src_row = rgba_data + static_cast<size_t>(y) * width * 4;
            uint32_t* dst_row = reinterpret_cast<uint32_t*>(dst_base + static_cast<size_t>(y) * locked.Pitch);
            for (int x = 0; x < width; ++x) {
                uint8_t r = src_row[x * 4 + 0];
                uint8_t g = src_row[x * 4 + 1];
                uint8_t b = src_row[x * 4 + 2];
                uint8_t a = src_row[x * 4 + 3];
                dst_row[x] = (static_cast<uint32_t>(a) << 24) |
                             (static_cast<uint32_t>(r) << 16) |
                             (static_cast<uint32_t>(g) << 8)  |
                             (static_cast<uint32_t>(b));
            }
        }
        d3d_tex->UnlockRect(0);
    }

    out.native_ptr = d3d_tex;
    out.width = width;
    out.height = height;
    return out;
}

void destroy_texture(Texture2D& tex) {
    if (tex.native_ptr) {
        static_cast<IDirect3DTexture9*>(tex.native_ptr)->Release();
        tex.native_ptr = nullptr;
    }
    tex.width = 0;
    tex.height = 0;
}

void draw_quad_2d(const Texture2D& tex, float x, float y, float w, float h) {
    if (!g_dev || !tex.native_ptr) return;

    const float x0 = x - 0.5f;
    const float y0 = y - 0.5f;
    const float x1 = x + w - 0.5f;
    const float y1 = y + h - 0.5f;

    QuadVertex quad[4] = {
        {x0, y0, 0.0f, 1.0f, 0.0f, 0.0f},
        {x1, y0, 0.0f, 1.0f, 1.0f, 0.0f},
        {x1, y1, 0.0f, 1.0f, 1.0f, 1.0f},
        {x0, y1, 0.0f, 1.0f, 0.0f, 1.0f},
    };

    g_dev->SetTexture(0, static_cast<IDirect3DTexture9*>(tex.native_ptr));
    g_dev->SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
    g_dev->SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
    g_dev->SetFVF(kQuadFVF);
    g_dev->DrawPrimitiveUP(D3DPT_TRIANGLEFAN, 2, quad, sizeof(QuadVertex));
    g_dev->SetTexture(0, nullptr);
}

} // namespace hal::gfx
#endif