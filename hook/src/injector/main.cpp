#include <windows.h>
#include <dwmapi.h>
#include <d3d11.h>
#include <tlhelp32.h>
#include <string>
#include <cstdio>
#include <mmsystem.h>
#include <imgui.h>
#include <imgui_impl_win32.h>
#include <imgui_impl_dx11.h>
#include "../shared/shared_defs.h"

#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "dwmapi.lib")

// ---- Globals ----
ID3D11Device*            g_pd3dDevice = nullptr;
ID3D11DeviceContext*     g_pd3dDeviceContext = nullptr;
IDXGISwapChain*          g_pSwapChain = nullptr;
ID3D11RenderTargetView*  g_mainRenderTargetView = nullptr;
SharedData*              g_SharedData = nullptr;
HANDLE                   g_hMapFile = nullptr;
HWND                     g_Hwnd = nullptr;
HWND                     g_McHwnd = nullptr;

bool g_Running     = true;
bool g_MenuOpened  = true;
bool g_EspEnabled  = true;

enum eLoaderState { STATE_SEARCHING, STATE_INJECTING, STATE_ACTIVE, STATE_ERROR };
eLoaderState g_State = STATE_SEARCHING;
std::string  g_StatusText = "Searching for Minecraft 1.8.9...";
float        g_Progress = 0.0f;

// ---- Forward Declarations ----
bool CreateDeviceD3D(HWND hWnd);
void CleanupDeviceD3D();
void CreateRenderTarget();
void CleanupRenderTarget();
LRESULT WINAPI WndProc(HWND, UINT, WPARAM, LPARAM);

// ---- Helpers ----
bool InjectDLL(DWORD procId, const char* dllPath) {
    HANDLE hProc = OpenProcess(PROCESS_ALL_ACCESS, FALSE, procId);
    if (!hProc) return false;

    size_t len = strlen(dllPath) + 1;
    void* loc = VirtualAllocEx(hProc, 0, len, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    if (!loc) { CloseHandle(hProc); return false; }

    WriteProcessMemory(hProc, loc, dllPath, len, 0);
    HANDLE hThread = CreateRemoteThread(hProc, 0, 0,
        (LPTHREAD_START_ROUTINE)LoadLibraryA, loc, 0, 0);
    if (hThread) {
        WaitForSingleObject(hThread, 5000); // Wait up to 5s for DLL to load
        CloseHandle(hThread);
    }
    CloseHandle(hProc);
    printf("[+] DLL Injected into PID %lu\n", procId);
    return true;
}

DWORD GetMinecraftPID() {
    HWND mc = FindWindowW(L"LWJGL", nullptr);
    if (!mc) return 0;
    DWORD pid = 0;
    GetWindowThreadProcessId(mc, &pid);
    return pid;
}

#include <cmath>
#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

// World-to-screen using pre-multiplied MVP matrix.
// The MODELVIEW is rotation-only. Positions must be relative to camera (renderPos).
bool WorldToScreen(Vec3 worldPos, SharedData* sd, int w, int h, ImVec2& screen) {
    if (!sd || !sd->matrices_valid) return false;

    float dx = worldPos.x - sd->render_pos.x;
    float dy = worldPos.y - sd->render_pos.y;
    float dz = worldPos.z - sd->render_pos.z;

    float* m = sd->mvp_matrix;
    float clipX = dx * m[0] + dy * m[4] + dz * m[8]  + m[12];
    float clipY = dx * m[1] + dy * m[5] + dz * m[9]  + m[13];
    float clipW = dx * m[3] + dy * m[7] + dz * m[11] + m[15];

    if (clipW < 0.1f) return false;

    float ndcX = clipX / clipW;
    float ndcY = clipY / clipW;

    screen.x = (w / 2.0f) * (ndcX + 1.0f);
    screen.y = (h / 2.0f) * (1.0f - ndcY);
    return true;
}

// ---- Loader UI ----
void RenderLoaderScreen(ImDrawList* dl, ImVec2 center, ImVec2 displaySize) {
    // Dark background
    dl->AddRectFilled(ImVec2(0, 0), displaySize, IM_COL32(10, 10, 10, 255));

    // Logo
    const char* logo = "HOOK";
    ImGui::SetWindowFontScale(4.5f);
    ImVec2 sz = ImGui::CalcTextSize(logo);
    dl->AddText(ImVec2(center.x - sz.x/2, center.y - sz.y/2), IM_COL32(140, 140, 140, 255), logo);
    ImGui::SetWindowFontScale(1.0f);

    // Progress dots
    if (g_State == STATE_SEARCHING) g_Progress += 0.002f;
    if (g_State == STATE_INJECTING) g_Progress += 0.005f;
    if (g_State == STATE_ACTIVE)    g_Progress = 1.0f;

    int   dots     = 10;
    float spacing  = 35.0f;
    float startX   = center.x - (dots * spacing) / 2;
    float dotY     = displaySize.y * 0.82f;

    for (int i = 0; i < dots; i++) {
        ImVec2 p(startX + i * spacing, dotY);
        bool lit = g_Progress >= (float)i / dots;
        dl->AddCircleFilled(p, 4.5f, lit ? IM_COL32(90, 90, 90, 255) : IM_COL32(25, 25, 25, 255), 32);
    }

    // Status
    ImVec2 stSz = ImGui::CalcTextSize(g_StatusText.c_str());
    dl->AddText(ImVec2(center.x - stSz.x/2, dotY + 25), IM_COL32(50, 50, 50, 255), g_StatusText.c_str());
}

// ---- Custom Toggle Switch Drawing ----
void DrawToggle(ImDrawList* dl, ImVec2 pos, bool* value, const char* id) {
    float w = 40.0f, h = 20.0f, r = h * 0.5f;
    ImVec2 p1(pos.x, pos.y);
    ImVec2 p2(pos.x + w, pos.y + h);
    
    ImU32 bgCol = *value ? IM_COL32(45, 180, 120, 255) : IM_COL32(50, 50, 50, 255);
    dl->AddRectFilled(p1, p2, bgCol, r);
    
    float knobX = *value ? (pos.x + w - r) : (pos.x + r);
    dl->AddCircleFilled(ImVec2(knobX, pos.y + r), r - 2.0f, IM_COL32(255, 255, 255, 255), 32);
    
    // Invisible button for click
    ImGui::SetCursorScreenPos(p1);
    if (ImGui::InvisibleButton(id, ImVec2(w, h))) *value = !*value;
}

int g_EspMode = 0; // 0=None, 1=2D External, 2=3D Internal
float g_EspColor[4] = { 0.1f, 0.6f, 1.0f, 0.8f }; // Premium Blue

// Menu State
bool g_EspShowSettings = true;
bool g_NameShowSettings = true;

// ---- Modern UI Redesign (Monochromatic Stealth Theme) ----
void RenderSettingsMenu(ImDrawList* dl, ImVec2 center, ImVec2 ds) {
    // Dim background
    dl->AddRectFilled(ImVec2(0, 0), ds, IM_COL32(0, 0, 0, 200));

    // Custom Monochromatic Style
    ImGuiStyle& style = ImGui::GetStyle();
    style.WindowRounding = 0.0f; // Sharp, modern look
    style.ChildRounding = 0.0f;
    style.FrameRounding = 0.0f;
    style.ScrollbarRounding = 0.0f;
    style.WindowBorderSize = 1.0f;
    
    style.Colors[ImGuiCol_WindowBg] = ImVec4(0.03f, 0.03f, 0.03f, 1.0f);
    style.Colors[ImGuiCol_ChildBg] = ImVec4(0.05f, 0.05f, 0.05f, 1.0f);
    style.Colors[ImGuiCol_Border] = ImVec4(0.15f, 0.15f, 0.15f, 1.0f);
    style.Colors[ImGuiCol_FrameBg] = ImVec4(0.07f, 0.07f, 0.07f, 1.0f);
    style.Colors[ImGuiCol_FrameBgHovered] = ImVec4(0.1f, 0.1f, 0.1f, 1.0f);
    style.Colors[ImGuiCol_Button] = ImVec4(0.08f, 0.08f, 0.08f, 1.0f);
    style.Colors[ImGuiCol_ButtonHovered] = ImVec4(0.12f, 0.12f, 0.12f, 1.0f);
    style.Colors[ImGuiCol_ButtonActive] = ImVec4(1.0f, 1.0f, 1.0f, 1.0f); // White flash on click
    style.Colors[ImGuiCol_Header] = ImVec4(0.15f, 0.15f, 0.15f, 1.0f);
    style.Colors[ImGuiCol_Text] = ImVec4(0.95f, 0.95f, 0.95f, 1.0f);
    style.Colors[ImGuiCol_CheckMark] = ImVec4(1.0f, 1.0f, 1.0f, 1.0f);
    style.Colors[ImGuiCol_SliderGrab] = ImVec4(0.4f, 0.4f, 0.4f, 1.0f);
    style.Colors[ImGuiCol_SliderGrabActive] = ImVec4(0.8f, 0.8f, 0.8f, 1.0f);

    float menuW = 750, menuH = 450;
    ImGui::SetNextWindowPos(ImVec2(center.x - menuW/2, center.y - menuH/2), ImGuiCond_Appearing);
    ImGui::SetNextWindowSize(ImVec2(menuW, menuH));
    
    ImGui::Begin("Hook Client##main", nullptr, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize);
    
    // Header
    ImDrawList* windowDl = ImGui::GetWindowDrawList();
    ImVec2 p = ImGui::GetWindowPos();
    windowDl->AddRectFilled(p, ImVec2(p.x + menuW, p.y + 40), IM_COL32(10, 10, 10, 255));
    windowDl->AddLine(ImVec2(p.x, p.y + 40), ImVec2(p.x + menuW, p.y + 40), IM_COL32(40, 40, 40, 255));
    
    ImGui::SetCursorPos(ImVec2(20, 12));
    ImGui::TextColored(ImVec4(1, 1, 1, 1), "Hook client");
    
    ImGui::SetCursorPos(ImVec2(menuW - 30, 10));
    if (ImGui::Button("X", ImVec2(20, 20))) {
        g_MenuOpened = false;
        LONG ex = GetWindowLong(g_Hwnd, GWL_EXSTYLE);
        SetWindowLong(g_Hwnd, GWL_EXSTYLE, ex | WS_EX_TRANSPARENT);
    }
    
    // Main Layout
    ImGui::SetCursorPos(ImVec2(30, 60));
    ImGui::BeginChild("Content", ImVec2(menuW - 60, menuH - 80));
    
    { // Visuals
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1, 1, 1, 0.5f));
        ImGui::Text("VISUALS");
        ImGui::PopStyleColor();
        ImGui::Separator();
        ImGui::Spacing();
        
        const char* espModes[] = { "OFF", "2D BOX", "3D BOX" };
        ImGui::SetNextItemWidth(250);
        ImGui::Combo("ESP RENDER MODE", &g_EspMode, espModes, IM_ARRAYSIZE(espModes));
        
        ImGui::Spacing();
        ImGui::ColorEdit4("ACCENT COLOR", g_EspColor, ImGuiColorEditFlags_NoInputs);
    }
    
    ImGui::EndChild();
    ImGui::End();

    // Sync to DLL
    if (g_SharedData) {
        g_SharedData->settings.esp_2d = (g_EspMode == 1);
        g_SharedData->settings.esp_3d = (g_EspMode == 2);
        memcpy(g_SharedData->settings.esp_color, g_EspColor, sizeof(float)*4);
    }
}

// ---- ESP Overlay ----
void RenderESP() {
    if (g_EspMode != 1 || !g_SharedData || g_SharedData->player_count == 0) return;
    if (!g_SharedData->matrices_valid || !g_McHwnd) return;

    // Only draw when game is focused
    HWND fg = GetForegroundWindow();
    if (fg != g_McHwnd && fg != g_Hwnd) return;

    RECT cr;
    GetClientRect(g_McHwnd, &cr);
    int w = cr.right - cr.left;
    int h = cr.bottom - cr.top;

    ImGui::SetNextWindowPos(ImVec2(0, 0));
    ImGui::SetNextWindowSize(ImGui::GetIO().DisplaySize);
    ImGui::Begin("##ESP", nullptr,
        ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoInputs |
        ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoScrollbar);
    ImDrawList* dl = ImGui::GetWindowDrawList();

    Vec3 rp = g_SharedData->render_pos;

    for (uint32_t i = 0; i < g_SharedData->player_count && i < MAX_PLAYERS; i++) {
        PlayerData& p = g_SharedData->players[i];
        if (!p.active) continue;
        // Interpolated entity position
        float pt = g_SharedData->partial_ticks;
        Vec3 iPos = {
            p.last_pos.x + (p.pos.x - p.last_pos.x) * pt,
            p.last_pos.y + (p.pos.y - p.last_pos.y) * pt,
            p.last_pos.z + (p.pos.z - p.last_pos.z) * pt
        };

        // Skip local player (distance check)
        float dx = iPos.x - rp.x;
        float dy = iPos.y - rp.y;
        float dz = iPos.z - rp.z;
        // Ignore Y distance for local player check to handle eye height
        if (dx*dx + dz*dz < 1.0f) continue;

        // Project feet and head
        ImVec2 foot, head;
        if (WorldToScreen(iPos, g_SharedData, w, h, foot)) {
            Vec3 hp = { iPos.x, iPos.y + (p.is_sneaking ? 1.54f : 1.8f), iPos.z };
            if (WorldToScreen(hp, g_SharedData, w, h, head)) {
                float bh = foot.y - head.y;
                if (bh < 2.0f) continue; // Too small to draw
                float bw = bh / 2.5f;

                ImU32 col = IM_COL32((int)(g_EspColor[0]*255), (int)(g_EspColor[1]*255), (int)(g_EspColor[2]*255), (int)(g_EspColor[3]*255));
                
                // Classic Full Box 2D
                float thickness = 1.5f;
                dl->AddRect(
                    ImVec2(head.x - bw/2, head.y),
                    ImVec2(head.x + bw/2, foot.y),
                    col, 0.0f, 0, thickness);

                // Subtle Outline
                dl->AddRect(
                    ImVec2(head.x - bw/2 - 1, head.y - 1),
                    ImVec2(head.x + bw/2 + 1, foot.y + 1),
                    IM_COL32(0, 0, 0, 150), 0.0f, 0, 1.0f);
            }
        }
    }
    ImGui::End();
}

// ---- Main Entry ----
int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE, LPSTR, int) {
    timeBeginPeriod(1); // Set Windows timer resolution to 1ms
    // Prevent multiple instances
    HANDLE hMutex = CreateMutexA(NULL, TRUE, "HookInjectorMutex");
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        CloseHandle(hMutex);
        return 0; // Already running, exit silently
    }

    // Register window class
    WNDCLASSEXW wc = { sizeof(wc), CS_CLASSDC, WndProc, 0L, 0L,
        GetModuleHandle(nullptr), nullptr, nullptr, nullptr, nullptr,
        L"HookOverlay", nullptr };
    RegisterClassExW(&wc);

    // Create a small loader window first (will expand after injection)
    int sw = GetSystemMetrics(SM_CXSCREEN);
    int sh = GetSystemMetrics(SM_CYSCREEN);
    int loaderW = 600, loaderH = 380;

    g_Hwnd = CreateWindowExW(
        WS_EX_TOPMOST | WS_EX_LAYERED,
        wc.lpszClassName, L"Hook",
        WS_POPUP,
        (sw - loaderW) / 2, (sh - loaderH) / 2, loaderW, loaderH,
        nullptr, nullptr, wc.hInstance, nullptr);

    SetLayeredWindowAttributes(g_Hwnd, RGB(0, 0, 0), 0, LWA_COLORKEY);
    MARGINS margins = { -1 };
    DwmExtendFrameIntoClientArea(g_Hwnd, &margins);

    if (!CreateDeviceD3D(g_Hwnd)) {
        printf("[!] D3D init failed\n");
        CleanupDeviceD3D();
        return 1;
    }

    ShowWindow(g_Hwnd, SW_SHOWDEFAULT);
    UpdateWindow(g_Hwnd);

    // ImGui init
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGui::StyleColorsDark();

    // Style tweaks
    ImGuiStyle& style = ImGui::GetStyle();
    style.WindowRounding   = 6.0f;
    style.FrameRounding    = 4.0f;
    style.Colors[ImGuiCol_WindowBg]   = ImVec4(0.07f, 0.07f, 0.07f, 0.94f);
    style.Colors[ImGuiCol_CheckMark]  = ImVec4(0.6f, 0.6f, 0.6f, 1.0f);
    style.Colors[ImGuiCol_FrameBg]    = ImVec4(0.15f, 0.15f, 0.15f, 1.0f);

    ImGui_ImplWin32_Init(g_Hwnd);
    ImGui_ImplDX11_Init(g_pd3dDevice, g_pd3dDeviceContext);

    // Load Premium Font
    ImGuiIO& io = ImGui::GetIO();
    ImFont* mainFont = io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\segoeui.ttf", 18.0f);
    if (!mainFont) io.Fonts->AddFontDefault();

    // *** Create shared memory so we can read what the DLL writes ***
    g_hMapFile = CreateFileMappingA(INVALID_HANDLE_VALUE, NULL,
        PAGE_READWRITE, 0, sizeof(SharedData), HOOK_SHARED_MEM_NAME);
    if (g_hMapFile)
        g_SharedData = (SharedData*)MapViewOfFile(g_hMapFile,
            FILE_MAP_ALL_ACCESS, 0, 0, sizeof(SharedData));
    printf("[+] Shared memory: %s\n", g_SharedData ? "OK" : "FAILED");

    printf("[*] Searching for Minecraft...\n");

    // ---- Main Loop ----
    while (g_Running) {
        MSG msg;
        while (PeekMessage(&msg, nullptr, 0U, 0U, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessage(&msg);
            if (msg.message == WM_QUIT) g_Running = false;
        }
        if (!g_Running) break;

        // ESC to close menu
        if (g_MenuOpened && (GetAsyncKeyState(VK_ESCAPE) & 0x8000)) {
            g_MenuOpened = false;
            LONG ex = GetWindowLong(g_Hwnd, GWL_EXSTYLE);
            SetWindowLong(g_Hwnd, GWL_EXSTYLE, ex | WS_EX_TRANSPARENT | WS_EX_TOOLWINDOW);
            ClipCursor(nullptr);
            Sleep(200); // Debounce
        }

        // Global INSERT toggle (works even when MC has focus)
        static bool insertWasDown = false;
        bool insertIsDown = (GetAsyncKeyState(VK_INSERT) & 0x8000) != 0;
        if (insertIsDown && !insertWasDown && g_State == STATE_ACTIVE) {
            g_MenuOpened = !g_MenuOpened;

            LONG ex = GetWindowLong(g_Hwnd, GWL_EXSTYLE);
            if (!g_MenuOpened) {
                SetWindowLong(g_Hwnd, GWL_EXSTYLE, ex | WS_EX_TRANSPARENT | WS_EX_TOOLWINDOW);
                ClipCursor(nullptr); // Release cursor
            } else {
                // Simulate pressing ESC so Minecraft opens the pause menu and releases raw mouse input
                keybd_event(VK_ESCAPE, 0, 0, 0);
                keybd_event(VK_ESCAPE, 0, KEYEVENTF_KEYUP, 0);
                
                SetWindowLong(g_Hwnd, GWL_EXSTYLE, (ex & ~WS_EX_TRANSPARENT) | WS_EX_TOOLWINDOW);
                SetForegroundWindow(g_Hwnd);
                // Lock cursor to our window so game doesn't get input
                RECT wr;
                GetWindowRect(g_Hwnd, &wr);
                ClipCursor(&wr);
            }
        }
        insertWasDown = insertIsDown;

        // Track Minecraft Window bounds dynamically
        if (g_State == STATE_ACTIVE) {
            static int missingFrames = 0;
            if (!g_McHwnd) g_McHwnd = FindWindowW(L"LWJGL", nullptr);
            
            if (!g_McHwnd) {
                missingFrames++;
                if (missingFrames > 60) { // Game closed (missing for 1 full second)
                    g_Running = false;
                    break;
                }
            } else {
                missingFrames = 0;
                RECT cr;
                GetClientRect(g_McHwnd, &cr);
                POINT tl = { cr.left, cr.top };
                ClientToScreen(g_McHwnd, &tl);
                int w = cr.right - cr.left;
                int h = cr.bottom - cr.top;

                // Ensure overlay tracks the game window exactly
                SetWindowPos(g_Hwnd, HWND_TOPMOST, tl.x, tl.y, w, h, SWP_NOACTIVATE);

                // Auto-resize D3D swap chain if window size changes
                static int lastW = 0, lastH = 0;
                if (w > 0 && h > 0 && (w != lastW || h != lastH)) {
                    CleanupRenderTarget();
                    g_pSwapChain->ResizeBuffers(0, w, h, DXGI_FORMAT_UNKNOWN, 0);
                    CreateRenderTarget();
                    lastW = w; lastH = h;
                }
            }
        } else {
            SetWindowPos(g_Hwnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        }

        // ---- Render ----
        ImGui_ImplDX11_NewFrame();
        ImGui_ImplWin32_NewFrame();
        ImGui::NewFrame();

        // Full-screen transparent canvas
        ImVec2 ds = ImGui::GetIO().DisplaySize;
        ImGui::SetNextWindowPos(ImVec2(0, 0));
        if (g_SharedData) {
            g_SharedData->viewport_width = (int)ds.x;
            g_SharedData->viewport_height = (int)ds.y;
        }

        ImGui::SetNextWindowSize(ds);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
        ImGui::Begin("##Main", nullptr,
            ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
            ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoScrollbar |
            ImGuiWindowFlags_NoBackground);

        ImDrawList* dl = ImGui::GetWindowDrawList();
        ImVec2 center(ds.x * 0.5f, ds.y * 0.5f);

        // State machine: Loader → Active
        if (g_State != STATE_ACTIVE) {
            RenderLoaderScreen(dl, center, ds);

            // Auto-injection logic
            static float lastTick = 0;
            if (ImGui::GetTime() - lastTick > 0.5f) {
                DWORD pid = GetMinecraftPID();
                if (g_State == STATE_SEARCHING && pid) {
                    g_State = STATE_INJECTING;
                    g_StatusText = "HANDSHAKING...";
                    printf("[*] Found Minecraft PID: %lu\n", pid);
                }
                else if (g_State == STATE_INJECTING && g_Progress > 0.7f) {
                    char path[MAX_PATH];
                    GetFullPathNameA("Hook.dll", MAX_PATH, path, nullptr);
                    printf("[*] Injecting: %s\n", path);
                    if (pid && InjectDLL(pid, path)) {
                        g_State = STATE_ACTIVE;
                        g_StatusText = "STABILIZED";
                        g_MenuOpened = false;
                        // Switch to click-through and hide from taskbar
                        LONG ex = GetWindowLong(g_Hwnd, GWL_EXSTYLE);
                        SetWindowLong(g_Hwnd, GWL_EXSTYLE, ex | WS_EX_TRANSPARENT | WS_EX_TOOLWINDOW);

                        printf("[+] Injection complete. Press INSERT for menu.\n");
                    }
                }
                lastTick = (float)ImGui::GetTime();
            }
        }
        else {
            // Active state: show menu if toggled
            if (g_MenuOpened) {
                RenderSettingsMenu(dl, center, ds);
            }
        }

        ImGui::End();
        ImGui::PopStyleVar();

        // Always render ESP on top (when active)
        if (g_State == STATE_ACTIVE) {
            RenderESP();
        }

        ImGui::Render();

        // Clear to fully transparent black so the overlay is see-through
        const float clear[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
        g_pd3dDeviceContext->OMSetRenderTargets(1, &g_mainRenderTargetView, nullptr);
        g_pd3dDeviceContext->ClearRenderTargetView(g_mainRenderTargetView, clear);
        ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
        g_pSwapChain->Present(0, 0); // Disable VSync to eliminate input lag
        Sleep(1); // Yield CPU time (sleeps ~1ms to keep CPU usage low while maintaining ~1000 FPS)
    }

    // Cleanup
    timeEndPeriod(1);
    if (g_SharedData) UnmapViewOfFile(g_SharedData);
    if (g_hMapFile)   CloseHandle(g_hMapFile);
    ImGui_ImplDX11_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();
    CleanupDeviceD3D();
    DestroyWindow(g_Hwnd);
    UnregisterClassW(wc.lpszClassName, wc.hInstance);
    return 0;
}

// ---- D3D Boilerplate ----
bool CreateDeviceD3D(HWND hWnd) {
    DXGI_SWAP_CHAIN_DESC sd = {};
    sd.BufferCount        = 2;
    sd.BufferDesc.Format  = DXGI_FORMAT_R8G8B8A8_UNORM;
    sd.BufferDesc.RefreshRate = { 60, 1 };
    sd.Flags              = DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH;
    sd.BufferUsage        = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.OutputWindow       = hWnd;
    sd.SampleDesc         = { 1, 0 };
    sd.Windowed           = TRUE;
    sd.SwapEffect         = DXGI_SWAP_EFFECT_DISCARD;

    D3D_FEATURE_LEVEL fl;
    const D3D_FEATURE_LEVEL fls[] = { D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_0 };
    if (D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0,
            fls, 2, D3D11_SDK_VERSION, &sd,
            &g_pSwapChain, &g_pd3dDevice, &fl, &g_pd3dDeviceContext) != S_OK)
        return false;
    CreateRenderTarget();
    return true;
}

void CreateRenderTarget() {
    ID3D11Texture2D* buf;
    g_pSwapChain->GetBuffer(0, IID_PPV_ARGS(&buf));
    g_pd3dDevice->CreateRenderTargetView(buf, nullptr, &g_mainRenderTargetView);
    buf->Release();
}

void CleanupDeviceD3D() {
    CleanupRenderTarget();
    if (g_pSwapChain)         { g_pSwapChain->Release();         g_pSwapChain = nullptr; }
    if (g_pd3dDeviceContext)  { g_pd3dDeviceContext->Release();  g_pd3dDeviceContext = nullptr; }
    if (g_pd3dDevice)         { g_pd3dDevice->Release();         g_pd3dDevice = nullptr; }
}

void CleanupRenderTarget() {
    if (g_mainRenderTargetView) { g_mainRenderTargetView->Release(); g_mainRenderTargetView = nullptr; }
}

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND, UINT, WPARAM, LPARAM);
LRESULT WINAPI WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (ImGui_ImplWin32_WndProcHandler(hWnd, msg, wParam, lParam)) return true;
    switch (msg) {
    case WM_SIZE:
        if (g_pd3dDevice && wParam != SIZE_MINIMIZED) {
            CleanupRenderTarget();
            g_pSwapChain->ResizeBuffers(0, LOWORD(lParam), HIWORD(lParam),
                DXGI_FORMAT_UNKNOWN, 0);
            CreateRenderTarget();
        }
        return 0;
    case WM_SYSCOMMAND:
        if ((wParam & 0xfff0) == SC_KEYMENU) return 0;
        break;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hWnd, msg, wParam, lParam);
}
