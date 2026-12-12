#pragma once
#include <Windows.h>
#include <cstdint>

struct WindowInfo {
    HWND hwnd = nullptr;
    int  x = 0;
    int  y = 0;
    int  width = 0;
    int  height = 0;
};

namespace window_util {

    inline HWND FindWindowByPID(uintptr_t pid) {
        struct Ctx { uintptr_t pid; HWND found; } ctx{ pid, nullptr };

        EnumWindows([](HWND hwnd, LPARAM lParam) -> BOOL {
            auto* c = reinterpret_cast<Ctx*>(lParam);

            DWORD wpid = 0;
            GetWindowThreadProcessId(hwnd, &wpid);
            if (wpid != c->pid)             return TRUE;
            if (!IsWindowVisible(hwnd))     return TRUE;
            if (GetWindow(hwnd, GW_OWNER))  return TRUE;

            RECT rc{};
            if (!GetClientRect(hwnd, &rc)) return TRUE;

            int w = rc.right - rc.left;
            int h = rc.bottom - rc.top;
            if (w < 200 || h < 200) return TRUE;

            c->found = hwnd;
            return FALSE;
            }, reinterpret_cast<LPARAM>(&ctx));

        return ctx.found;
    }

    inline bool GetGameWindowRect(HWND gameHwnd, WindowInfo& out) {
        if (!gameHwnd || !IsWindow(gameHwnd)) return false;

        RECT rc{};
        if (!GetClientRect(gameHwnd, &rc)) return false;

        POINT topLeft{ rc.left, rc.top };
        ClientToScreen(gameHwnd, &topLeft);

        out.hwnd = gameHwnd;
        out.x = topLeft.x;
        out.y = topLeft.y;
        out.width = rc.right - rc.left;
        out.height = rc.bottom - rc.top;

        return out.width > 0 && out.height > 0;
    }
}