// src/d3d9_tex_viewer.cpp
#include "tww_tex_decode.h"
#include "tww_j3d2.h"
#include "hal_tww_bridge.h"

#include <d3d9.h>
#include <windows.h>
#include <cstdio>

namespace {

struct TexturedVertex {
    float x, y, z, rhw;
    float u, v;
};

constexpr DWORD kFvfTextured = D3DFVF_XYZRHW | D3DFVF_TEX1;

struct ViewerState {
    IDirect3D9* d3d = nullptr;
    IDirect3DDevice9* dev = nullptr;
    const hal_tww::J3d2ModelView* model = nullptr;
    size_t currentIdx = 0;
    IDirect3DTexture9* currentTex = nullptr;
    bool quit = false;
};

void ReleaseCurrentTexture(ViewerState& st) {
    if (st.currentTex) {
        st.currentTex->Release();
        st.currentTex = nullptr;
    }
}

bool UploadJ3d2TextureToD3d9(ViewerState& st, size_t idx) {
    ReleaseCurrentTexture(st);
    if (!st.dev || !st.model || st.model->textureCount == 0) {
        return false;
    }
    const size_t safeIdx = idx % st.model->textureCount;
    const hal_tww::J3d2TextureInfo& ti = st.model->textures[safeIdx];

    if (ti.format != 0xE) {
        std::printf("[d3d9] Textura #%zu tem formato 0x%X (apenas CMPR 0xE implementado neste viewer)\n",
                    safeIdx, ti.format);
        return false;
    }

    uint8_t* rgba = nullptr;
    size_t rgbaSize = 0;
    if (!hal_tww::DecodeCmprToRgba8(ti.dataPtr, ti.btiImageSize, ti.width, ti.height,
                                   &rgba, &rgbaSize)) {
        std::printf("[d3d9] Falha ao decodificar CMPR da textura #%zu\n", safeIdx);
        return false;
    }

    IDirect3DTexture9* tex = nullptr;
    HRESULT hr = st.dev->CreateTexture(
        ti.width, ti.height, 1, 0,
        D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &tex, nullptr);

    if (FAILED(hr) || !tex) {
        hal_tww::FreeAligned(rgba);
        std::printf("[d3d9] CreateTexture falhou (hr=0x%08lX)\n", static_cast<unsigned long>(hr));
        return false;
    }

    D3DLOCKED_RECT lr{};
    hr = tex->LockRect(0, &lr, nullptr, 0);
    if (SUCCEEDED(hr) && lr.pBits) {
        for (UINT y = 0; y < ti.height; ++y) {
            uint8_t* dstRow = static_cast<uint8_t*>(lr.pBits) + y * static_cast<size_t>(lr.Pitch);
            const uint8_t* srcRow = rgba + y * static_cast<size_t>(ti.width) * 4u;
            for (UINT x = 0; x < ti.width; ++x) {
                const uint8_t r = srcRow[x * 4u + 0];
                const uint8_t g = srcRow[x * 4u + 1];
                const uint8_t b = srcRow[x * 4u + 2];
                const uint8_t a = srcRow[x * 4u + 3];
                // D3DFMT_A8R8G8B8 em little-endian (PC) = 0xAARRGGBB -> bytes B, G, R, A
                dstRow[x * 4u + 0] = b;
                dstRow[x * 4u + 1] = g;
                dstRow[x * 4u + 2] = r;
                dstRow[x * 4u + 3] = a;
            }
        }
        tex->UnlockRect(0);
    }

    hal_tww::FreeAligned(rgba);
    st.currentTex = tex;
    st.currentIdx = safeIdx;
    std::printf("[d3d9] Exibindo TEX1 #%zu (%ux%u CMPR)\n", safeIdx, ti.width, ti.height);
    return true;
}

LRESULT CALLBACK ViewerWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    ViewerState* st = reinterpret_cast<ViewerState*>(GetWindowLongPtrA(hwnd, GWLP_USERDATA));
    switch (msg) {
        case WM_CREATE: {
            CREATESTRUCT* cs = reinterpret_cast<CREATESTRUCT*>(lParam);
            SetWindowLongPtrA(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(cs->lpCreateParams));
            return 0;
        }
        case WM_KEYDOWN:
            if (st) {
                if (wParam == VK_ESCAPE) {
                    st->quit = true;
                    PostQuitMessage(0);
                } else if (wParam == VK_RIGHT || wParam == VK_TAB) {
                    UploadJ3d2TextureToD3d9(*st, st->currentIdx + 1);
                } else if (wParam == VK_LEFT) {
                    const size_t n = st->model ? st->model->textureCount : 1;
                    UploadJ3d2TextureToD3d9(*st, (st->currentIdx + n - 1) % n);
                }
            }
            return 0;
        case WM_DESTROY:
            if (st) {
                st->quit = true;
            }
            PostQuitMessage(0);
            return 0;
        default:
            return DefWindowProcA(hwnd, msg, wParam, lParam);
    }
}

void RenderFrame(ViewerState& st, int width, int height) {
    if (!st.dev) {
        return;
    }
    st.dev->Clear(0, nullptr, D3DCLEAR_TARGET, D3DCOLOR_XRGB(20, 28, 42), 1.0f, 0);
    if (SUCCEEDED(st.dev->BeginScene())) {
        if (st.currentTex && st.model && st.model->textureCount > 0) {
            const hal_tww::J3d2TextureInfo& ti = st.model->textures[st.currentIdx];
            // Centraliza mantendo proporcao dentro de 1280x720 (com margem)
            const float maxW = static_cast<float>(width) * 0.75f;
            const float maxH = static_cast<float>(height) * 0.75f;
            const float aspect = static_cast<float>(ti.width) / static_cast<float>(ti.height);
            float drawW = maxW;
            float drawH = drawW / aspect;
            if (drawH > maxH) {
                drawH = maxH;
                drawW = drawH * aspect;
            }
            const float left = (static_cast<float>(width) - drawW) * 0.5f;
            const float top  = (static_cast<float>(height) - drawH) * 0.5f;
            const float right = left + drawW;
            const float bottom = top + drawH;

            TexturedVertex quad[4] = {
                { left,  top,    0.0f, 1.0f, 0.0f, 0.0f },
                { right, top,    0.0f, 1.0f, 1.0f, 0.0f },
                { left,  bottom, 0.0f, 1.0f, 0.0f, 1.0f },
                { right, bottom, 0.0f, 1.0f, 1.0f, 1.0f },
            };

            st.dev->SetTexture(0, st.currentTex);
            st.dev->SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
            st.dev->SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
            st.dev->SetFVF(kFvfTextured);
            st.dev->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, quad, sizeof(TexturedVertex));
        }
        st.dev->EndScene();
    }
    st.dev->Present(nullptr, nullptr, nullptr, nullptr);
}

} // namespace

namespace hal_tww {

bool RunD3d9Tex1Viewer(const J3d2ModelView& model, int width, int height) {
    if (model.textureCount == 0) {
        std::printf("[d3d9] Nenhuma textura no TEX1 para exibir\n");
        return false;
    }

    ViewerState st{};
    st.model = &model;

    WNDCLASSEXA wc{};
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = ViewerWndProc;
    wc.hInstance = GetModuleHandleA(nullptr);
    wc.hCursor = LoadCursorA(nullptr, IDC_ARROW);
    wc.lpszClassName = "WW2X360_D3D9_TexViewer";
    RegisterClassExA(&wc);

    RECT wr{ 0, 0, width, height };
    AdjustWindowRect(&wr, WS_OVERLAPPEDWINDOW, FALSE);

    HWND hwnd = CreateWindowExA(
        0, wc.lpszClassName,
        "WW2X360 - Direct3D 9 TEX1 Viewer (ESQ/DIR trocam textura, ESC sai)",
        WS_OVERLAPPEDWINDOW | WS_VISIBLE,
        CW_USEDEFAULT, CW_USEDEFAULT,
        wr.right - wr.left, wr.bottom - wr.top,
        nullptr, nullptr, wc.hInstance, &st);

    if (!hwnd) {
        return false;
    }

    st.d3d = Direct3DCreate9(D3D_SDK_VERSION);
    if (!st.d3d) {
        DestroyWindow(hwnd);
        return false;
    }

    D3DPRESENT_PARAMETERS pp{};
    pp.Windowed = TRUE;
    pp.SwapEffect = D3DSWAPEFFECT_DISCARD;
    pp.BackBufferFormat = D3DFMT_UNKNOWN;
    pp.BackBufferWidth = static_cast<UINT>(width);
    pp.BackBufferHeight = static_cast<UINT>(height);
    pp.hDeviceWindow = hwnd;

    HRESULT hr = st.d3d->CreateDevice(
        D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, hwnd,
        D3DCREATE_SOFTWARE_VERTEXPROCESSING, &pp, &st.dev);

    if (FAILED(hr) || !st.dev) {
        st.d3d->Release();
        DestroyWindow(hwnd);
        std::printf("[d3d9] CreateDevice falhou (hr=0x%08lX)\n", static_cast<unsigned long>(hr));
        return false;
    }

    UploadJ3d2TextureToD3d9(st, 0);

    MSG msg{};
    while (!st.quit) {
        while (PeekMessageA(&msg, nullptr, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) {
                st.quit = true;
                break;
            }
            TranslateMessage(&msg);
            DispatchMessageA(&msg);
        }
        if (!st.quit) {
            RenderFrame(st, width, height);
        }
    }

    ReleaseCurrentTexture(st);
    if (st.dev) st.dev->Release();
    if (st.d3d) st.d3d->Release();
    DestroyWindow(hwnd);
    return true;
}

} // namespace hal_tww