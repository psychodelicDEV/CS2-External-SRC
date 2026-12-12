#pragma once

#include <Windows.h>
#include <d3d9.h>
#include <d3dx9.h>
#include <string>
#include <atomic>

// Dimensões LÓGICAS — usadas pra W2S e cálculos internos.
// Sempre batem com a resolução REAL do CS2.
extern int  WINDOW_W;
extern int  WINDOW_H;

// Dimensões do BACKBUFFER D3D — fixas em 1920x1080.
// Nunca mudam, nunca resetam.
extern const int BACKBUFFER_W;
extern const int BACKBUFFER_H;

extern HWND g_gameHwnd;

namespace renderer {

    inline LPDIRECT3D9          pD3D = nullptr;
    inline LPDIRECT3DDEVICE9    pDevice = nullptr;
    inline D3DPRESENT_PARAMETERS d3dpp = {};
    inline HWND                 hwnd = nullptr;

    inline std::atomic<bool>    running{ true };
    inline std::atomic<bool>    resizePending{ false };

    bool init(HWND hWnd);
    void destroy();
    void updateSize();

    namespace draw {
        void line(D3DXVECTOR2 a, D3DXVECTOR2 b, D3DCOLOR color);
        void box(D3DXVECTOR2 topLeft, D3DXVECTOR2 bottomRight, D3DCOLOR color);
        void filled_rect(D3DXVECTOR2 tl, D3DXVECTOR2 br, D3DCOLOR color);
        void circle(D3DXVECTOR2 center, float radius, int segments, D3DCOLOR color);
        void text(D3DXVECTOR2 pos, const std::string& str, D3DCOLOR color, bool centered);
    }
}

namespace window {
    HWND InitWindow(HINSTANCE hInstance);
}