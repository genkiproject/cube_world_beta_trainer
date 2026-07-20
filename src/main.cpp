#include "AppUI.h"
#include "Logger.h"
#include "TrainerEngine.h"

#include <Windows.h>
#include <d3d11.h>
#include <dwmapi.h>

#include <imgui.h>
#include <imgui_impl_dx11.h>
#include <imgui_impl_win32.h>

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <iterator>

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(
    HWND window,
    UINT message,
    WPARAM wParam,
    LPARAM lParam);

namespace {

ID3D11Device* gDevice = nullptr;
ID3D11DeviceContext* gDeviceContext = nullptr;
IDXGISwapChain* gSwapChain = nullptr;
ID3D11RenderTargetView* gRenderTarget = nullptr;
UINT gPendingWidth = 0;
UINT gPendingHeight = 0;

void createRenderTarget() {
    ID3D11Texture2D* backBuffer = nullptr;
    if (SUCCEEDED(gSwapChain->GetBuffer(0, IID_PPV_ARGS(&backBuffer)))) {
        gDevice->CreateRenderTargetView(backBuffer, nullptr, &gRenderTarget);
        backBuffer->Release();
    }
}

void cleanupRenderTarget() {
    if (gRenderTarget) {
        gRenderTarget->Release();
        gRenderTarget = nullptr;
    }
}

bool createDevice(HWND window) {
    DXGI_SWAP_CHAIN_DESC description{};
    description.BufferCount = 2;
    description.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    description.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    description.OutputWindow = window;
    description.SampleDesc.Count = 1;
    description.Windowed = TRUE;
    description.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

    constexpr D3D_FEATURE_LEVEL requested[] = {
        D3D_FEATURE_LEVEL_11_0,
        D3D_FEATURE_LEVEL_10_0
    };
    D3D_FEATURE_LEVEL selected{};
    const HRESULT result = D3D11CreateDeviceAndSwapChain(
        nullptr,
        D3D_DRIVER_TYPE_HARDWARE,
        nullptr,
        0,
        requested,
        static_cast<UINT>(std::size(requested)),
        D3D11_SDK_VERSION,
        &description,
        &gSwapChain,
        &gDevice,
        &selected,
        &gDeviceContext);
    if (FAILED(result)) {
        return false;
    }
    createRenderTarget();
    return true;
}

void cleanupDevice() {
    cleanupRenderTarget();
    if (gSwapChain) {
        gSwapChain->Release();
        gSwapChain = nullptr;
    }
    if (gDeviceContext) {
        gDeviceContext->Release();
        gDeviceContext = nullptr;
    }
    if (gDevice) {
        gDevice->Release();
        gDevice = nullptr;
    }
}

void applyStyle() {
    ImGui::StyleColorsDark();
    ImGuiStyle& style = ImGui::GetStyle();
    style.WindowPadding = ImVec2(14, 14);
    style.FramePadding = ImVec2(10, 7);
    style.ItemSpacing = ImVec2(10, 8);
    style.WindowRounding = 10.0f;
    style.ChildRounding = 8.0f;
    style.FrameRounding = 6.0f;
    style.PopupRounding = 8.0f;
    style.ScrollbarRounding = 8.0f;
    style.GrabRounding = 6.0f;
    style.WindowBorderSize = 0.0f;
    style.ChildBorderSize = 1.0f;

    auto& colors = style.Colors;
    colors[ImGuiCol_WindowBg] = ImVec4(0.055f, 0.067f, 0.090f, 1.0f);
    colors[ImGuiCol_ChildBg] = ImVec4(0.075f, 0.090f, 0.120f, 1.0f);
    colors[ImGuiCol_PopupBg] = ImVec4(0.075f, 0.090f, 0.120f, 0.98f);
    colors[ImGuiCol_Border] = ImVec4(0.16f, 0.19f, 0.25f, 1.0f);
    colors[ImGuiCol_FrameBg] = ImVec4(0.105f, 0.125f, 0.165f, 1.0f);
    colors[ImGuiCol_FrameBgHovered] = ImVec4(0.15f, 0.20f, 0.28f, 1.0f);
    colors[ImGuiCol_FrameBgActive] = ImVec4(0.18f, 0.27f, 0.39f, 1.0f);
    colors[ImGuiCol_Button] = ImVec4(0.12f, 0.34f, 0.56f, 1.0f);
    colors[ImGuiCol_ButtonHovered] = ImVec4(0.16f, 0.45f, 0.73f, 1.0f);
    colors[ImGuiCol_ButtonActive] = ImVec4(0.12f, 0.38f, 0.64f, 1.0f);
    colors[ImGuiCol_Header] = ImVec4(0.12f, 0.30f, 0.49f, 0.75f);
    colors[ImGuiCol_HeaderHovered] = ImVec4(0.16f, 0.42f, 0.68f, 0.75f);
    colors[ImGuiCol_HeaderActive] = ImVec4(0.18f, 0.48f, 0.78f, 0.88f);
    colors[ImGuiCol_CheckMark] = ImVec4(0.25f, 0.70f, 1.0f, 1.0f);
    colors[ImGuiCol_SliderGrab] = ImVec4(0.25f, 0.65f, 0.96f, 1.0f);
}

std::filesystem::path applicationDirectory() {
    std::wstring buffer(32768, L'\0');
    const DWORD length = GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
    buffer.resize(length);
    return std::filesystem::path(buffer).parent_path();
}

LRESULT WINAPI windowProcedure(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    if (ImGui_ImplWin32_WndProcHandler(window, message, wParam, lParam)) {
        return TRUE;
    }
    switch (message) {
    case WM_SIZE:
        if (wParam != SIZE_MINIMIZED) {
            gPendingWidth = static_cast<UINT>(LOWORD(lParam));
            gPendingHeight = static_cast<UINT>(HIWORD(lParam));
        }
        return 0;
    case WM_SYSCOMMAND:
        if ((wParam & 0xFFF0) == SC_KEYMENU) {
            return 0;
        }
        break;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    default:
        break;
    }
    return DefWindowProcW(window, message, wParam, lParam);
}

} // namespace

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);

    WNDCLASSEXW windowClass{
        sizeof(WNDCLASSEXW),
        CS_CLASSDC,
        windowProcedure,
        0,
        0,
        instance,
        nullptr,
        LoadCursorW(nullptr, IDC_ARROW),
        nullptr,
        nullptr,
        L"CubeWorldBetaTrainerWindow",
        nullptr
    };
    RegisterClassExW(&windowClass);

    HWND window = CreateWindowExW(
        0,
        windowClass.lpszClassName,
        L"Cube World Beta 可视化修改器",
        WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT,
        CW_USEDEFAULT,
        1240,
        820,
        nullptr,
        nullptr,
        instance,
        nullptr);
    if (!window || !createDevice(window)) {
        cleanupDevice();
        UnregisterClassW(windowClass.lpszClassName, instance);
        MessageBoxW(nullptr, L"DirectX 11 初始化失败。", L"Cube World Trainer", MB_ICONERROR);
        return 1;
    }

    ShowWindow(window, SW_SHOWDEFAULT);
    UpdateWindow(window);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    io.IniFilename = nullptr;
    applyStyle();

    const char* fonts[] = {
        "C:\\Windows\\Fonts\\msyh.ttc",
        "C:\\Windows\\Fonts\\msyhbd.ttc",
        "C:\\Windows\\Fonts\\simhei.ttf"
    };
    bool fontLoaded = false;
    for (const char* font : fonts) {
        if (std::filesystem::exists(font) &&
            io.Fonts->AddFontFromFileTTF(
                font,
                18.0f,
                nullptr,
                io.Fonts->GetGlyphRangesChineseFull())) {
            fontLoaded = true;
            break;
        }
    }
    if (!fontLoaded) {
        io.Fonts->AddFontDefault();
    }

    ImGui_ImplWin32_Init(window);
    ImGui_ImplDX11_Init(gDevice, gDeviceContext);

    const auto appDirectory = applicationDirectory();
    cw::Logger logger;
    logger.initialize(appDirectory / "logs");
    logger.info("Cube World Beta Trainer 启动。");
    cw::TrainerEngine engine(logger, appDirectory);
    engine.initialize();
    cw::AppUI ui(logger);

    auto previous = std::chrono::steady_clock::now();
    bool done = false;
    while (!done) {
        MSG message{};
        while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&message);
            DispatchMessageW(&message);
            if (message.message == WM_QUIT) {
                done = true;
            }
        }
        if (done) {
            break;
        }

        if (gPendingWidth != 0 && gPendingHeight != 0) {
            cleanupRenderTarget();
            gSwapChain->ResizeBuffers(0, gPendingWidth, gPendingHeight, DXGI_FORMAT_UNKNOWN, 0);
            gPendingWidth = 0;
            gPendingHeight = 0;
            createRenderTarget();
        }

        const auto now = std::chrono::steady_clock::now();
        const float delta = std::chrono::duration<float>(now - previous).count();
        previous = now;
        engine.update(std::clamp(delta, 0.0f, 0.25f));

        ImGui_ImplDX11_NewFrame();
        ImGui_ImplWin32_NewFrame();
        ImGui::NewFrame();
        ui.render(engine);
        ImGui::Render();

        constexpr float clearColor[4] = {0.055f, 0.067f, 0.090f, 1.0f};
        gDeviceContext->OMSetRenderTargets(1, &gRenderTarget, nullptr);
        gDeviceContext->ClearRenderTargetView(gRenderTarget, clearColor);
        ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
        gSwapChain->Present(1, 0);
    }

    engine.detach();
    ImGui_ImplDX11_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();
    cleanupDevice();
    DestroyWindow(window);
    UnregisterClassW(windowClass.lpszClassName, instance);
    return 0;
}
