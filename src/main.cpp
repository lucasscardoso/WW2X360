#include "hal_mem.h"
#include "hal_fs.h"
#include "hal_input.h"
#include "hal_audio_stub.h"
#include "hal_gfx_d3d9.h"

#include <cstdio>
#include <vector>

#if defined(_WIN32) && !defined(_XBOX)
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
        "WW2X360 - Build 0.1 (D3D9 720p)",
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
    std::printf("=== WW2X360 - Build 0.1 (Boot + D3D9 720p + HAL Base) ===\n");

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
    gfx_cfg.vsync  = true;

    if (!hal::gfx::init(gfx_cfg, hwnd_arg)) {
        std::printf("[BOOT][ERR] Falha ao inicializar Direct3D 9 em 720p.\n");
        hal::audio::shutdown_stub();
#if defined(_WIN32) && !defined(_XBOX)
        DestroyWindow(static_cast<HWND>(hwnd_arg));
#endif
        return 1;
    }

    // Teste de alocação alinhada de 128 bytes (VMX128 / DMA)
    void* aligned_buf = hal::mem::alloc_aligned(2048, 128);
    if (aligned_buf) {
        std::printf("[BOOT] Buffer alinhado (128B) alocado em %p\n", aligned_buf);
        hal::mem::free_aligned(aligned_buf);
    }

    // Teste de leitura de arquivo extraído da pasta do jogo
    std::vector<uint8_t> bnr_data;
    if (hal::fs::read_all_bytes_aligned("opening.bnr", bnr_data, 128)) {
        std::printf("[BOOT] opening.bnr carregado (%zu bytes), magic=%.4s\n",
                    bnr_data.size(),
                    bnr_data.size() >= 4 ? reinterpret_cast<const char*>(bnr_data.data()) : "????");
    } else {
        std::printf("[BOOT][WARN] opening.bnr nao encontrado no caminho base atual.\n");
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

        // Alterna sutilmente o tom de fundo quando o analógico esquerdo se move
        uint32_t clear_color = pad.connected ? 0xFF1F3A5F : 0xFF1A2438;
        hal::gfx::begin_frame(clear_color);
        hal::gfx::end_frame();

        if ((frame_count % 120) == 0) {
            std::printf("[LOOP] frame=%u pad=%d LX=%.2f LY=%.2f\n",
                        frame_count, pad.connected ? 1 : 0, pad.lx, pad.ly);
        }
        ++frame_count;
    }

    hal::gfx::shutdown();
    hal::audio::shutdown_stub();

#if defined(_WIN32) && !defined(_XBOX)
    if (hwnd_arg) {
        DestroyWindow(static_cast<HWND>(hwnd_arg));
    }
#endif

    std::printf("=== Build 0.1 finalizado com seguranca ===\n");
    return 0;
}