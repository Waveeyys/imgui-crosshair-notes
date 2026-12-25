#include "overlay_state.h"

#include "imgui.h"
#include "imgui_impl_dx11.h"
#include "imgui_impl_win32.h"

#include <d3d11.h>
#include <dwmapi.h>
#include <windows.h>

#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "dwmapi.lib")

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

static ID3D11Device* g_device = nullptr;
static ID3D11DeviceContext* g_context = nullptr;
static IDXGISwapChain* g_swapchain = nullptr;
static ID3D11RenderTargetView* g_rtv = nullptr;

static void SetClickThrough(HWND hwnd, bool click_through) {
    LONG_PTR ex_style = GetWindowLongPtrA(hwnd, GWL_EXSTYLE);
    if (click_through) {
        ex_style |= WS_EX_TRANSPARENT;
    } else {
        ex_style &= ~WS_EX_TRANSPARENT;
    }
    SetWindowLongPtrA(hwnd, GWL_EXSTYLE, ex_style);
}

static void DrawCrosshair(const OverlayConfig& cfg, ImVec2 center) {
    if (!cfg.show_crosshair) return;

    ImDrawList* dl = ImGui::GetForegroundDrawList();
    ImU32 col = ImGui::ColorConvertFloat4ToU32(ImVec4(cfg.color[0], cfg.color[1], cfg.color[2], cfg.color[3]));
    ImU32 outline_col = IM_COL32(0, 0, 0, static_cast<int>(cfg.color[3] * 220.0f));

    auto draw_segments = [&](ImU32 stroke, float extra_thickness) {
        float t = cfg.thickness + extra_thickness;
        dl->AddLine(ImVec2(center.x - cfg.gap - cfg.length, center.y),
                    ImVec2(center.x - cfg.gap, center.y), stroke, t);
        dl->AddLine(ImVec2(center.x + cfg.gap, center.y),
                    ImVec2(center.x + cfg.gap + cfg.length, center.y), stroke, t);
        dl->AddLine(ImVec2(center.x, center.y - cfg.gap - cfg.length),
                    ImVec2(center.x, center.y - cfg.gap), stroke, t);
        dl->AddLine(ImVec2(center.x, center.y + cfg.gap),
                    ImVec2(center.x, center.y + cfg.gap + cfg.length), stroke, t);

        if (cfg.show_dot) {
            dl->AddCircleFilled(center, cfg.dot_radius + (extra_thickness * 0.5f), stroke);
        }
    };

    if (cfg.outline) {
        draw_segments(outline_col, 2.0f);
    }
    draw_segments(col, 0.0f);
}

static bool CreateDeviceD3D(HWND hwnd) {
    DXGI_SWAP_CHAIN_DESC sd{};
    sd.BufferCount = 2;
    sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.OutputWindow = hwnd;
    sd.SampleDesc.Count = 1;
    sd.Windowed = TRUE;
    sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

    UINT flags = 0;
    D3D_FEATURE_LEVEL feature_level;
    const D3D_FEATURE_LEVEL levels[2] = { D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_0 };

    if (D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, flags,
                                      levels, 2, D3D11_SDK_VERSION, &sd,
                                      &g_swapchain, &g_device, &feature_level, &g_context) != S_OK) {
        return false;
    }

    ID3D11Texture2D* back_buffer = nullptr;
    g_swapchain->GetBuffer(0, IID_PPV_ARGS(&back_buffer));
    g_device->CreateRenderTargetView(back_buffer, nullptr, &g_rtv);
    back_buffer->Release();
    return true;
}

static void CleanupDeviceD3D() {
    if (g_rtv) { g_rtv->Release(); g_rtv = nullptr; }
    if (g_swapchain) { g_swapchain->Release(); g_swapchain = nullptr; }
    if (g_context) { g_context->Release(); g_context = nullptr; }
    if (g_device) { g_device->Release(); g_device = nullptr; }
}

static LRESULT WINAPI WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (ImGui_ImplWin32_WndProcHandler(hWnd, msg, wParam, lParam)) return true;

    switch (msg) {
        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcA(hWnd, msg, wParam, lParam);
}

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE, LPSTR, int) {
    const int screen_w = GetSystemMetrics(SM_CXSCREEN);
    const int screen_h = GetSystemMetrics(SM_CYSCREEN);

    WNDCLASSEXA wc{ sizeof(wc), CS_CLASSDC, WndProc, 0L, 0L, hInstance,
                    nullptr, nullptr, nullptr, nullptr, "ImGuiCrosshairOverlay", nullptr };
    RegisterClassExA(&wc);

    DWORD ex_style = WS_EX_TOPMOST | WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOOLWINDOW;
    HWND hwnd = CreateWindowExA(ex_style, wc.lpszClassName, "Crosshair & Notes",
                                WS_POPUP, 0, 0, screen_w, screen_h,
                                nullptr, nullptr, wc.hInstance, nullptr);

    MARGINS margins = { -1, -1, -1, -1 };
    DwmExtendFrameIntoClientArea(hwnd, &margins);

    if (!CreateDeviceD3D(hwnd)) {
        CleanupDeviceD3D();
        UnregisterClassA(wc.lpszClassName, wc.hInstance);
        return 1;
    }

    ShowWindow(hwnd, SW_SHOWDEFAULT);
    UpdateWindow(hwnd);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    ImGui::StyleColorsDark();

    ImGui_ImplWin32_Init(hwnd);
    ImGui_ImplDX11_Init(g_device, g_context);

    OverlayConfig cfg;
    const std::string preset_path = "presets/default.json";
    LoadPreset(preset_path, cfg);

    bool prev_f8 = false;
    bool prev_f9 = false;
    bool running = true;

    while (running) {
        MSG msg;
        while (PeekMessageA(&msg, nullptr, 0U, 0U, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessageA(&msg);
            if (msg.message == WM_QUIT) running = false;
        }
        if (!running) break;

        bool f8 = (GetAsyncKeyState(VK_F8) & 0x8000) != 0;
        if (f8 && !prev_f8) {
            cfg.interactive = !cfg.interactive;
            SetClickThrough(hwnd, !cfg.interactive);
            if (cfg.interactive) SetForegroundWindow(hwnd);
        }
        prev_f8 = f8;

        bool f9 = (GetAsyncKeyState(VK_F9) & 0x8000) != 0;
        if (f9 && !prev_f9) {
            cfg.visible = !cfg.visible;
            ShowWindow(hwnd, cfg.visible ? SW_SHOWNOACTIVATE : SW_HIDE);
        }
        prev_f9 = f9;

        ImGui_ImplDX11_NewFrame();
        ImGui_ImplWin32_NewFrame();
        ImGui::NewFrame();

        if (cfg.visible) {
            DrawCrosshair(cfg, ImVec2(screen_w * 0.5f, screen_h * 0.5f));

            if (cfg.show_notes && !cfg.interactive) {
                ImGui::SetNextWindowPos(ImVec2(24.0f, 24.0f), ImGuiCond_Always);
                ImGui::SetNextWindowBgAlpha(0.65f);
                ImGui::Begin("##NotesHUD", nullptr,
                             ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize |
                             ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav);
                ImGui::TextUnformatted(cfg.notes);
                ImGui::End();
            }

            if (cfg.interactive) {
                ImGui::SetNextWindowSize(ImVec2(380.0f, 430.0f), ImGuiCond_FirstUseEver);
                if (ImGui::Begin("Crosshair & Scratchpad (F8: Lock | F9: Hide)")) {
                    if (ImGui::BeginTabBar("Tabs")) {
                        if (ImGui::BeginTabItem("Crosshair")) {
                            ImGui::Checkbox("Enable Crosshair", &cfg.show_crosshair);
                            ImGui::Checkbox("Center Dot", &cfg.show_dot);
                            ImGui::Checkbox("Outline", &cfg.outline);
                            ImGui::SliderFloat("Gap", &cfg.gap, 0.0f, 40.0f, "%.1f");
                            ImGui::SliderFloat("Length", &cfg.length, 1.0f, 40.0f, "%.1f");
                            ImGui::SliderFloat("Thickness", &cfg.thickness, 1.0f, 8.0f, "%.1f");
                            ImGui::SliderFloat("Dot Radius", &cfg.dot_radius, 0.5f, 8.0f, "%.1f");
                            ImGui::ColorEdit4("Color", cfg.color);
                            ImGui::EndTabItem();
                        }

                        if (ImGui::BeginTabItem("Scratchpad")) {
                            ImGui::Checkbox("Show Pinned Notes in HUD", &cfg.show_notes);
                            ImGui::InputTextMultiline("##notes", cfg.notes, sizeof(cfg.notes),
                                                     ImVec2(-1.0f, 230.0f));
                            ImGui::EndTabItem();
                        }
                        ImGui::EndTabBar();
                    }

                    ImGui::Separator();
                    if (ImGui::Button("Save Preset")) SavePreset(preset_path, cfg);
                    ImGui::SameLine();
                    if (ImGui::Button("Reload")) LoadPreset(preset_path, cfg);
                    ImGui::SameLine();
                    if (ImGui::Button("Lock (F8)")) {
                        cfg.interactive = false;
                        SetClickThrough(hwnd, true);
                    }
                }
                ImGui::End();
            }
        }

        ImGui::Render();
        const float clear_color[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
        g_context->OMSetRenderTargets(1, &g_rtv, nullptr);
        g_context->ClearRenderTargetView(g_rtv, clear_color);
        ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
        g_swapchain->Present(1, 0);
    }

    ImGui_ImplDX11_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();
    CleanupDeviceD3D();
    UnregisterClassA(wc.lpszClassName, wc.hInstance);
    return 0;
}
