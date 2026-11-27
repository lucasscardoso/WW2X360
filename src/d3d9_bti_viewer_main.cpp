#include "hal_tww_bridge.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <d3d9.h>

#include <cstdio>
#include <cstring>

namespace {

struct Vertex2D {
    float x, y, z, rhw;
    float u, v;
};

constexpr DWORD kFvfVertex2D = D3DFVF_XYZRHW | D3DFVF_TEX1;

bool g_Running = true;
bool g_AlphaBlendEnabled = false;

LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_CLOSE:
            g_Running = false;
            DestroyWindow(hwnd);
            return 0;
        case WM_DESTROY:
            g_Running = false;
            PostQuitMessage(0);
            return 0;
        case WM_KEYDOWN:
            if (wParam == VK_ESCAPE) {
                g_Running = false;
                PostMessage(hwnd, WM_CLOSE, 0, 0);
                return 0;
            }
            if (wParam == 'A') {
                g_AlphaBlendEnabled = !g_AlphaBlendEnabled;
                std::printf("[d3d9] AlphaBlend = %s\n", g_AlphaBlendEnabled ? "ON" : "OFF");
                return 0;
            }
            break;
        default:
            break;
    }
    return DefWindowProcA(hwnd, msg, wParam, lParam);
}

void LogDecodedStats(const hal_tww::DecodedTexture& tex) {
    if (!tex.rgba32Data || tex.rgba32Size < 4) {
        return;
    }
    uint8_t maxRgb = 0;
    uint8_t maxAlpha = 0;
    size_t nonZeroAlphaPixels = 0;

    const size_t pixelCount = tex.rgba32Size / 4u;
    for (size_t i = 0; i < pixelCount; ++i) {
        const uint8_t r = tex.rgba32Data[i * 4u + 0];
        const uint8_t g = tex.rgba32Data[i * 4u + 1];
        const uint8_t b = tex.rgba32Data[i * 4u + 2];
        const uint8_t a = tex.rgba32Data[i * 4u + 3];

        if (r > maxRgb) maxRgb = r;
        if (g > maxRgb) maxRgb = g;
        if (b > maxRgb) maxRgb = b;
        if (a > maxAlpha) maxAlpha = a;
        if (a > 0) ++nonZeroAlphaPixels;
    }

    std::printf("[d3d9] Stats RGBA: maxRGB=%u, maxAlpha=%u, alpha>0=%zu/%zu pixels\n",
                maxRgb, maxAlpha, nonZeroAlphaPixels, pixelCount);
}

IDirect3DTexture9* CreateTextureFromDecoded(IDirect3DDevice9* device,
                                            const hal_tww::DecodedTexture& tex) {
    if (!device || !tex.rgba32Data || tex.width == 0 || tex.height == 0) {
        return nullptr;
    }

    IDirect3DTexture9* d3dTex = nullptr;
    HRESULT hr = device->CreateTexture(
        tex.width,
        tex.height,
        1,
        0,
        D3DFMT_A8R8G8B8,
        D3DPOOL_MANAGED,
        &d3dTex,
        nullptr);

    if (FAILED(hr) || !d3dTex) {
        std::printf("[d3d9] Falha ao criar textura D3D9 (hr=0x%08lX)\n",
                    static_cast<unsigned long>(hr));
        return nullptr;
    }

    D3DLOCKED_RECT locked{};
    hr = d3dTex->LockRect(0, &locked, nullptr, 0);
    if (FAILED(hr) || !locked.pBits) {
        d3dTex->Release();
        return nullptr;
    }

    uint8_t* dstBase = static_cast<uint8_t*>(locked.pBits);
    for (uint32_t y = 0; y < tex.height; ++y) {
        uint32_t* dstRow = reinterpret_cast<uint32_t*>(dstBase + static_cast<size_t>(y) * locked.Pitch);
        const uint8_t* srcRow = tex.rgba32Data + static_cast<size_t>(y) * tex.width * 4u;
        for (uint32_t x = 0; x < tex.width; ++x) {
            const uint8_t r = srcRow[x * 4u + 0];
            const uint8_t g = srcRow[x * 4u + 1];
            const uint8_t b = srcRow[x * 4u + 2];
            const uint8_t a = srcRow[x * 4u + 3];
            dstRow[x] = (static_cast<uint32_t>(a) << 24) |
                        (static_cast<uint32_t>(r) << 16) |
                        (static_cast<uint32_t>(g) << 8)  |
                         static_cast<uint32_t>(b);
        }
    }

    d3dTex->UnlockRect(0);
    return d3dTex;
}

} // namespace

int main(int argc, char** argv) {
    const char* assetsRoot = (argc > 1) ? argv[1] : "/c/ww2x360/gcm_extract";
    const char* btiPath    = (argc > 2) ? argv[2] : "res/placename/pn_02.bti";

    hal_tww::Config cfg{};
    cfg.assetsRootPath  = assetsRoot;
    cfg.twwRefSourceDir = "C:/ww2x360/tww";
    cfg.width           = 1280;
    cfg.height          = 720;
    cfg.enableAudioStub = true;

    if (!hal_tww::Initialize(cfg)) {
        std::printf("[d3d9] Falha ao inicializar hal_tww\n");
        return 1;
    }

    hal_tww::DecodedTexture tex{};
    if (!hal_tww::LoadAndDecodeBti(btiPath, tex)) {
        std::printf("[d3d9] Falha ao carregar/decodificar '%s'\n", btiPath);
        hal_tww::Shutdown();
        return 1;
    }

    LogDecodedStats(tex);

    HINSTANCE hInstance = GetModuleHandleA(nullptr);
    WNDCLASSA wc{};
    wc.lpfnWndProc   = WndProc;
    wc.hInstance     = hInstance;
    wc.lpszClassName = "WW2X360_D3D9_Viewer";
    wc.hCursor       = LoadCursorA(nullptr, IDC_ARROW);

    if (!RegisterClassA(&wc)) {
        hal_tww::FreeDecodedTexture(tex);
        hal_tww::Shutdown();
        return 1;
    }

    RECT rect{0, 0, static_cast<LONG>(cfg.width), static_cast<LONG>(cfg.height)};
    AdjustWindowRect(&rect, WS_OVERLAPPEDWINDOW, FALSE);

    HWND hwnd = CreateWindowExA(
        0,
        wc.lpszClassName,
        "WW2X360 - BTI Direct3D 9 Viewer (1280x720) [A: Alpha | ESC: Sair]",
        WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT, CW_USEDEFAULT,
        rect.right - rect.left,
        rect.bottom - rect.top,
        nullptr, nullptr, hInstance, nullptr);

    if (!hwnd) {
        hal_tww::FreeDecodedTexture(tex);
        hal_tww::Shutdown();
        return 1;
    }

    ShowWindow(hwnd, SW_SHOW);
    UpdateWindow(hwnd);

    IDirect3D9* d3d9 = Direct3DCreate9(D3D_SDK_VERSION);
    if (!d3d9) {
        std::printf("[d3d9] Falha em Direct3DCreate9\n");
        DestroyWindow(hwnd);
        hal_tww::FreeDecodedTexture(tex);
        hal_tww::Shutdown();
        return 1;
    }

    D3DPRESENT_PARAMETERS d3dpp{};
    d3dpp.Windowed             = TRUE;
    d3dpp.SwapEffect           = D3DSWAPEFFECT_DISCARD;
    d3dpp.BackBufferFormat     = D3DFMT_UNKNOWN;
    d3dpp.BackBufferWidth      = cfg.width;
    d3dpp.BackBufferHeight     = cfg.height;
    d3dpp.hDeviceWindow        = hwnd;
    d3dpp.PresentationInterval = D3DPRESENT_INTERVAL_ONE;

    IDirect3DDevice9* device = nullptr;
    HRESULT hr = d3d9->CreateDevice(
        D3DADAPTER_DEFAULT,
        D3DDEVTYPE_HAL,
        hwnd,
        D3DCREATE_SOFTWARE_VERTEXPROCESSING,
        &d3dpp,
        &device);

    if (FAILED(hr) || !device) {
        std::printf("[d3d9] Falha ao criar device D3D9 (hr=0x%08lX)\n",
                    static_cast<unsigned long>(hr));
        d3d9->Release();
        DestroyWindow(hwnd);
        hal_tww::FreeDecodedTexture(tex);
        hal_tww::Shutdown();
        return 1;
    }

    const uint32_t texW = tex.width;
    const uint32_t texH = tex.height;

    IDirect3DTexture9* d3dTex = CreateTextureFromDecoded(device, tex);
    hal_tww::FreeDecodedTexture(tex);

    if (!d3dTex) {
        device->Release();
        d3d9->Release();
        DestroyWindow(hwnd);
        hal_tww::Shutdown();
        return 1;
    }

    const float drawW = static_cast<float>(texW) * 2.0f;
    const float drawH = static_cast<float>(texH) * 2.0f;
    const float left  = (static_cast<float>(cfg.width) - drawW) * 0.5f;
    const float top   = (static_cast<float>(cfg.height) - drawH) * 0.5f;
    const float right = left + drawW;
    const float bot   = top + drawH;

    const Vertex2D quad[4] = {
        { left - 0.5f,  top - 0.5f, 0.0f, 1.0f, 0.0f, 0.0f },
        { right - 0.5f, top - 0.5f, 0.0f, 1.0f, 1.0f, 0.0f },
        { left - 0.5f,  bot - 0.5f, 0.0f, 1.0f, 0.0f, 1.0f },
        { right - 0.5f, bot - 0.5f, 0.0f, 1.0f, 1.0f, 1.0f },
    };

    device->SetRenderState(D3DRS_LIGHTING, FALSE);
    device->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
    device->SetRenderState(D3DRS_ZENABLE, D3DZB_FALSE);
    device->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
    device->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
    device->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
    device->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
    device->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
    device->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
    device->SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_POINT);
    device->SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_POINT);

    g_Running = true;
    while (g_Running) {
        MSG msg{};
        while (PeekMessageA(&msg, nullptr, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) {
                g_Running = false;
            }
            TranslateMessage(&msg);
            DispatchMessageA(&msg);
        }
        if (!g_Running) {
            break;
        }

        hal_tww::TickFrame(1.0f / 60.0f);

        device->SetRenderState(D3DRS_ALPHABLENDENABLE, g_AlphaBlendEnabled ? TRUE : FALSE);
        device->Clear(0, nullptr, D3DCLEAR_TARGET, D3DCOLOR_XRGB(20, 32, 56), 1.0f, 0);
        if (SUCCEEDED(device->BeginScene())) {
            device->SetFVF(kFvfVertex2D);
            device->SetTexture(0, d3dTex);
            device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, quad, sizeof(Vertex2D));
            device->EndScene();
        }
        device->Present(nullptr, nullptr, nullptr, nullptr);
    }

    d3dTex->Release();
    device->Release();
    d3d9->Release();
    DestroyWindow(hwnd);
    hal_tww::Shutdown();
    return 0;
}