#include "hal_mem.h"
#include "hal_fs.h"
#include "hal_input.h"
#include "hal_audio_stub.h"
#include "hal_gfx_d3d9.h"
#include "tww_bti.h"

#include <cstdio>
#include <vector>

#if defined(_WIN32) && !defined(_XBOX)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

namespace {
LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;
        default:
            return DefWindowProcA(hwnd, msg, wParam, lParam);
    }
}

HWND create_pc_test_window(int width, int height) {
    HINSTANCE hInstance = GetModuleHandleA(nullptr);
    WNDCLASSA wc{};
    wc.lpfnWndProc   = WndProc;
    wc.hInstance     = hInstance;
    wc.lpszClassName = "WW2X360_D3D9_TestWindow";
    RegisterClassA(&wc);

    RECT rect{0, 0, width, height};
    AdjustWindowRect(&rect, WS_OVERLAPPEDWINDOW, FALSE);

    return CreateWindowExA(
        0,
        wc.lpszClassName,
        "WW2X360 - Build 0.2 (D3D9 720p)",
        WS_OVERLAPPEDWINDOW | WS_VISIBLE,
        CW_USEDEFAULT,
        CW_USEDEFAULT,
        rect.right - rect.left,
        rect.bottom - rect.top,
        nullptr,
        nullptr,
        hInstance,
        nullptr
    );
}
} // namespace
#endif

int main() {
    std::printf("=== WW2X360 - Build 0.2 (Quad com textura .bti) ===\n");

    hal::audio::init_stub();

    void* hwnd_arg = nullptr;
#if defined(_WIN32) && !defined(_XBOX)
    HWND hwnd = create_pc_test_window(1280, 720);
    if (!hwnd) {
        std::printf("[BOOT][ERR] Falha ao criar janela de teste no PC.\n");
        hal::audio::shutdown_stub();
        return 1;
    }
    hwnd_arg = hwnd;
#endif

    hal::gfx::Config gfx_cfg{};
    gfx_cfg.width  = 1280;
    gfx_cfg.height = 720;

    if (!hal::gfx::init(gfx_cfg, hwnd_arg)) {
        std::printf("[BOOT][ERR] Falha ao inicializar Direct3D 9 em 720p.\n");
        hal::audio::shutdown_stub();
#if defined(_WIN32) && !defined(_XBOX)
        DestroyWindow(static_cast<HWND>(hwnd_arg));
#endif
        return 1;
    }

    // Se pn_19.bti estiver em C:\ww2x360\teste\pn_19.bti, descomente a linha abaixo:
    // hal::fs::set_base_path("C:\\ww2x360\\teste");

    hal::gfx::Texture2D test_tex{};
    std::vector<uint8_t> bti_data;
    if (hal::fs::read_all_bytes_aligned("teste\\pn_19.bti", bti_data, 128)) {
        std::printf("[BOOT] pn_19.bti carregado (%zu bytes)\n", bti_data.size());

        tww::tex::DecodedTexture decoded{};
        const size_t expected_pixels = static_cast<size_t>(decoded.width) * decoded.height;
        if (tww::tex::decode_bti(bti_data.data(), bti_data.size(), decoded) &&
            decoded.width > 0 && decoded.height > 0 &&
            decoded.argb_pixels.size() == static_cast<size_t>(decoded.width) * decoded.height) {
            std::vector<uint8_t> rgba_bytes(decoded.argb_pixels.size() * 4);
            for (size_t i = 0; i < decoded.argb_pixels.size(); ++i) {
                const uint32_t px = decoded.argb_pixels[i];
                rgba_bytes[i * 4 + 0] = static_cast<uint8_t>((px >> 16) & 0xFF); // R
                rgba_bytes[i * 4 + 1] = static_cast<uint8_t>((px >> 8)  & 0xFF); // G
                rgba_bytes[i * 4 + 2] = static_cast<uint8_t>(px         & 0xFF); // B
                rgba_bytes[i * 4 + 3] = static_cast<uint8_t>((px >> 24) & 0xFF); // A
            }
            (void)expected_pixels;

            test_tex = hal::gfx::create_texture_rgba8(
                static_cast<int>(decoded.width),
                static_cast<int>(decoded.height),
                rgba_bytes.data()
            );
            std::printf("[BOOT] pn_19.bti decodificado: %ux%u (fmt=0x%X), tex=%p\n",
                        decoded.width, decoded.height, decoded.format, test_tex.native_ptr);
        } else {
            std::printf("[BOOT][WARN] Falha ao decodificar pn_19.bti.\n");
        }
    } else {
        std::printf("[BOOT][WARN] pn_19.bti nao encontrado; renderizando apenas clear_color.\n");
    }

    bool running = true;
    uint32_t frame_count = 0;

    while (running && frame_count < 600) {
#if defined(_WIN32) && !defined(_XBOX)
        MSG msg{};
        while (PeekMessageA(&msg, nullptr, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) {
                running = false;
            }
            TranslateMessage(&msg);
            DispatchMessageA(&msg);
        }
        if (!running) break;
#endif

        hal::input::PadState pad{};
        hal::input::poll(0, pad);
        hal::audio::update_stub(1.0f / 30.0f);

        uint32_t clear_color = pad.connected ? 0xFF1F3A5F : 0xFF1A2438;
        hal::gfx::begin_frame(clear_color);

        if (test_tex.native_ptr != nullptr) {
            hal::gfx::draw_quad_2d(test_tex, 440.0f, 160.0f, 400.0f, 400.0f);
        }

        hal::gfx::end_frame();

        if ((frame_count % 120) == 0) {
            std::printf("[LOOP] frame=%u pad=%d LX=%.2f LY=%.2f\n",
                        frame_count, pad.connected ? 1 : 0, pad.lx, pad.ly);
        }
        ++frame_count;
    }

    hal::gfx::destroy_texture(test_tex);
    hal::gfx::shutdown();
    hal::audio::shutdown_stub();

#if defined(_WIN32) && !defined(_XBOX)
    if (hwnd_arg) {
        DestroyWindow(static_cast<HWND>(hwnd_arg));
    }
#endif

    std::printf("=== Build 0.2 finalizado com seguranca ===\n");
    return 0;
}