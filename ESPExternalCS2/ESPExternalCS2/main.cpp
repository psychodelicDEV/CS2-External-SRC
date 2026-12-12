#include "renderer/renderer.h"
#include "cheats/esp.h"
#include "cheats/aimbot.h"

#include <thread>
#include <atomic>
#include <iostream>
#include <Windows.h>
#include <string>
#include <random>
#include <chrono>

static std::atomic<bool> g_titleRunning{ true };

static std::string RandomString(size_t length) {
    static const char chars[] =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZ"
        "abcdefghijklmnopqrstuvwxyz"
        "0123456789";

    static thread_local std::mt19937 rng(std::random_device{}());
    std::uniform_int_distribution<> dist(0, sizeof(chars) - 2);

    std::string str;
    str.reserve(length);
    for (size_t i = 0; i < length; i++)
        str += chars[dist(rng)];
    return str;
}

static void UpdateConsoleTitleThread() {
    while (g_titleRunning.load(std::memory_order_relaxed)) {
        if (HWND c = GetConsoleWindow())
            SetConsoleTitleA(RandomString(32).c_str());
        std::this_thread::sleep_for(std::chrono::milliseconds(5000));
    }
}

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance,
    LPSTR lpCmdLine, int nCmdShow)
{
    (void)hPrevInstance; (void)lpCmdLine; (void)nCmdShow;

    SetProcessDPIAware();

    AllocConsole();
    FILE* fp = nullptr;
    freopen_s(&fp, "CONOUT$", "w", stdout);
    freopen_s(&fp, "CONOUT$", "w", stderr);
    freopen_s(&fp, "CONIN$", "r", stdin);
    std::ios::sync_with_stdio(true);

    SetPriorityClass(GetCurrentProcess(), NORMAL_PRIORITY_CLASS);

    std::thread(UpdateConsoleTitleThread).detach();
    std::cout << "[Cheat] Inicializando...\n";

    uintptr_t pID = memory::GetProcID(L"cs2.exe");
    if (!pID) {
        std::cerr << "[ERRO] cs2.exe nao encontrado.\n";
        g_titleRunning = false;
        FreeConsole();
        return -1;
    }

    esp::modBase = memory::GetModuleBaseAddress(pID, L"client.dll");
    if (!esp::modBase) {
        std::cerr << "[ERRO] client.dll nao encontrada.\n";
        g_titleRunning = false;
        FreeConsole();
        return -1;
    }
    aimbot::modBase = esp::modBase;

    std::cout << "[PID]:      " << pID << "\n";
    std::cout << "[MODBASE]:  0x" << std::hex << esp::modBase << std::dec << "\n";

    HWND hwnd = window::InitWindow(hInstance);
    if (!hwnd) { g_titleRunning = false; FreeConsole(); return -1; }

    if (!renderer::init(hwnd)) {
        renderer::destroy();
        UnregisterClass(L"Purple External", hInstance);
        g_titleRunning = false;
        FreeConsole();
        return -1;
    }

    std::cout << "[Overlay] " << WINDOW_W << "x" << WINDOW_H << "\n";
    std::cout << "[Cheat] INSERT = sair | CTRL = aimbot\n";

    esp::running = true;

    // ============ UMA THREAD SÓ ============
    // Loop unificado: lê memória + renderiza no mesmo thread.
    // Sem thread separada = sem contenção = menos delay.
    MSG msg = { 0 };
    bool overlayVisible = true;

    while (!GetAsyncKeyState(VK_INSERT) && renderer::running) {
        if (PeekMessage(&msg, NULL, 0, 0, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessage(&msg);
            continue;
        }

        if (renderer::resizePending.load(std::memory_order_acquire)) {
            renderer::updateSize();
        }

        // Verifica foco
        HWND fg = GetForegroundWindow();
        HWND target = g_gameHwnd ? g_gameHwnd : hwnd;
        HWND fgRoot = GetAncestor(fg, GA_ROOT);
        HWND targetRoot = GetAncestor(target, GA_ROOT);

        bool shouldShow = (fg == target) || (fgRoot == targetRoot);

        if (shouldShow != overlayVisible) {
            overlayVisible = shouldShow;
            ShowWindow(hwnd, shouldShow ? SW_SHOWNOACTIVATE : SW_HIDE);
        }

        if (!shouldShow) {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
            continue;
        }

        // ============ ATUALIZA ESP (lê memória) ============
        esp::update();

        // ============ AIMBOT (só com CTRL) ============
        const bool aimKeyHeld = (GetAsyncKeyState(aimbot::aimKey) & 0x8000) != 0;
        if (aimKeyHeld) aimbot::frame();

        // ============ RENDERIZA ============
        esp::frame();

        std::this_thread::sleep_for(std::chrono::milliseconds(8));
    }

    esp::running = false;

    renderer::destroy();
    UnregisterClass(L"Purple External", hInstance);

    g_titleRunning = false;
    FreeConsole();
    return 0;
}