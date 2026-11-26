#include "hal_gfx_d3d9.h"
#include <cstdio>

namespace hal::gfx {

namespace {
#if defined(_WIN32) || defined(_XBOX)
    IDirect3D9*       g_d3d    = nullptr;
    IDirect3DDevice9* g_device = nullptr;
#endif
    bool g_initialized = false;
} // namespace

bool init(const Config& cfg, void* window_or_hwnd) {
    if (g_initialized) return true;

#if defined(_WIN32) || defined(_XBOX)
    g_d3d = Direct3DCreate9(D3D_SDK_VERSION);
    if (!g_d3d) {
        std::printf("[HAL][GFX][ERR] Direct3DCreate9 falhou.\n");
        return false;
    }

    D3DPRESENT_PARAMETERS d3dpp{};
    d3dpp.BackBufferWidth            = cfg.width;
    d3dpp.BackBufferHeight           = cfg.height;
    d3dpp.BackBufferFormat           = D3DFMT_A8R8G8B8;
    d3dpp.BackBufferCount            = 1;
    d3dpp.EnableAutoDepthStencil     = TRUE;
    d3dpp.AutoDepthStencilFormat     = D3DFMT_D24S8;
    d3dpp.SwapEffect                 = D3DSWAPEFFECT_DISCARD;
    d3dpp.PresentationInterval       = cfg.vsync ? D3DPRESENT_INTERVAL_ONE : D3DPRESENT_INTERVAL_IMMEDIATE;

#if defined(_XBOX)
    (void)window_or_hwnd;
    d3dpp.Windowed                   = FALSE;
    d3dpp.FrontBufferFormat          = D3DFMT_LE_X8R8G8B8;
    d3dpp.MultiSampleType            = D3DMULTISAMPLE_NONE;
#else
    HWND hwnd = static_cast<HWND>(window_or_hwnd);
    d3dpp.Windowed                   = TRUE;
    d3dpp.hDeviceWindow              = hwnd;
#endif

    HRESULT hr = g_d3d->CreateDevice(
        D3DADAPTER_DEFAULT,
        D3DDEVTYPE_HAL,
#if defined(_XBOX)
        nullptr,
#else
        static_cast<HWND>(window_or_hwnd),
#endif
        D3DCREATE_HARDWARE_VERTEXPROCESSING,
        &d3dpp,
        &g_device
    );

    if (FAILED(hr) || !g_device) {
        std::printf("[HAL][GFX][ERR] CreateDevice falhou (hr=0x%08X).\n", static_cast<unsigned>(hr));
        shutdown();
        return false;
    }

    g_device->SetRenderState(D3DRS_ZENABLE, TRUE);
    g_device->SetRenderState(D3DRS_LIGHTING, FALSE);
    g_initialized = true;
    std::printf("[HAL][GFX] Direct3D 9 inicializado em %ux%u.\n", cfg.width, cfg.height);
    return true;
#else
    (void)cfg;
    (void)window_or_hwnd;
    std::printf("[HAL][GFX][WARN] Backend D3D9 indisponivel nesta plataforma.\n");
    return false;
#endif
}

void begin_frame(uint32_t clear_argb) {
#if defined(_WIN32) || defined(_XBOX)
    if (!g_initialized || !g_device) return;
    g_device->Clear(
        0,
        nullptr,
        D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER,
        static_cast<D3DCOLOR>(clear_argb),
        1.0f,
        0
    );
    g_device->BeginScene();
#else
    (void)clear_argb;
#endif
}

void end_frame() {
#if defined(_WIN32) || defined(_XBOX)
    if (!g_initialized || !g_device) return;
    g_device->EndScene();
    g_device->Present(nullptr, nullptr, nullptr, nullptr);
#endif
}

void shutdown() {
#if defined(_WIN32) || defined(_XBOX)
    if (g_device) {
        g_device->Release();
        g_device = nullptr;
    }
    if (g_d3d) {
        g_d3d->Release();
        g_d3d = nullptr;
    }
#endif
    g_initialized = false;
    std::printf("[HAL][GFX] Direct3D 9 encerrado.\n");
}

#if defined(_WIN32) || defined(_XBOX)
IDirect3DDevice9* get_device() {
    return g_device;
}
#endif  

} // namespace hal::gfx