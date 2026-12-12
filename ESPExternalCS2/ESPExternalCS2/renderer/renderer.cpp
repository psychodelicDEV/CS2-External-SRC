#include "renderer.h"
#include "../utils/window.h"
#include "../memory/memory.h"

#pragma comment(lib, "d3d9.lib")
#pragma comment(lib, "d3dx9.lib")

// ==================== Globais ====================
int        WINDOW_W = 1920;
int        WINDOW_H = 1080;
const int  BACKBUFFER_W = 1920;
const int  BACKBUFFER_H = 1080;
HWND       g_gameHwnd = nullptr;

static LPD3DXFONT     g_font = nullptr;
static HWND           g_overlayHwnd = nullptr;
static const wchar_t* kWndClass = L"Purple External";

// ==================== WndProc ====================
static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_DESTROY:
        renderer::running = false;
        PostQuitMessage(0);
        return 0;

    case WM_SIZE:
        if (wParam != SIZE_MINIMIZED) {
            renderer::resizePending.store(true, std::memory_order_release);
        }
        return 0;

    case WM_ERASEBKGND:
        return 1;
    }
    return DefWindowProc(hwnd, msg, wParam, lParam);
}

// ==================== Janela — LWA_COLORKEY ====================
HWND window::InitWindow(HINSTANCE hInstance) {
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInstance;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hbrBackground = nullptr;
    wc.lpszClassName = kWndClass;

    if (!RegisterClassExW(&wc)) return nullptr;

    HWND hwnd = CreateWindowExW(
        WS_EX_TOPMOST | WS_EX_TRANSPARENT | WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
        kWndClass, L"",
        WS_POPUP,
        0, 0, 1920, 1080,
        nullptr, nullptr, hInstance, nullptr);

    if (!hwnd) return nullptr;

    // ============ LWA_COLORKEY ============
    // Remove pixels que são EXATAMENTE RGB(0,0,0). O Clear do D3D
    // usa XRGB(0,0,0) que produz preto puro — bate com a cor-key.
    SetLayeredWindowAttributes(hwnd, RGB(0, 0, 0), 0, LWA_COLORKEY);

    ShowWindow(hwnd, SW_SHOWNOACTIVATE);
    UpdateWindow(hwnd);

    g_overlayHwnd = hwnd;
    return hwnd;
}

// ==================== D3D PP ====================
static void BuildD3DPP(D3DPRESENT_PARAMETERS& pp) {
    ZeroMemory(&pp, sizeof(pp));
    pp.Windowed = TRUE;
    pp.SwapEffect = D3DSWAPEFFECT_DISCARD;
    pp.BackBufferFormat = D3DFMT_A8R8G8B8;
    pp.BackBufferWidth = BACKBUFFER_W;
    pp.BackBufferHeight = BACKBUFFER_H;
    pp.EnableAutoDepthStencil = FALSE;
    pp.PresentationInterval = D3DPRESENT_INTERVAL_DEFAULT;
    pp.hDeviceWindow = g_overlayHwnd;
    pp.MultiSampleType = D3DMULTISAMPLE_NONE;
}

// ==================== Init ====================
bool renderer::init(HWND hWnd) {
    hwnd = hWnd;

    g_gameHwnd = window_util::FindWindowByPID(memory::pID);
    if (!g_gameHwnd) g_gameHwnd = hWnd;

    WindowInfo wi{};
    if (!window_util::GetGameWindowRect(g_gameHwnd, wi)) {
        RECT rc{};
        GetClientRect(hWnd, &rc);
        wi.x = 0; wi.y = 0;
        wi.width = rc.right - rc.left;
        wi.height = rc.bottom - rc.top;
    }

    SetWindowPos(hWnd, HWND_TOPMOST,
        wi.x, wi.y, wi.width, wi.height,
        SWP_NOACTIVATE | SWP_SHOWWINDOW);

    WINDOW_W = wi.width;
    WINDOW_H = wi.height;

    pD3D = Direct3DCreate9(D3D_SDK_VERSION);
    if (!pD3D) return false;

    BuildD3DPP(d3dpp);

    if (FAILED(pD3D->CreateDevice(
        D3DADAPTER_DEFAULT,
        D3DDEVTYPE_HAL,
        hWnd,
        D3DCREATE_HARDWARE_VERTEXPROCESSING | D3DCREATE_MULTITHREADED,
        &d3dpp,
        &pDevice))) {
        return false;
    }

    pDevice->SetRenderState(D3DRS_LIGHTING, FALSE);
    pDevice->SetRenderState(D3DRS_ZENABLE, FALSE);
    pDevice->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
    pDevice->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
    pDevice->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
    pDevice->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
    pDevice->SetRenderState(D3DRS_FOGENABLE, FALSE);
    pDevice->SetRenderState(D3DRS_STENCILENABLE, FALSE);

    D3DXFONT_DESCA desc{};
    desc.Height = 14;
    desc.Width = 0;
    desc.Weight = FW_NORMAL;
    desc.MipLevels = 1;
    desc.Italic = FALSE;
    desc.CharSet = DEFAULT_CHARSET;
    desc.OutputPrecision = OUT_DEFAULT_PRECIS;
    desc.Quality = DEFAULT_QUALITY;
    desc.PitchAndFamily = DEFAULT_PITCH | FF_DONTCARE;
    strcpy_s(desc.FaceName, "Verdana");

    D3DXCreateFontIndirectA(pDevice, &desc, &g_font);

    return true;
}

void renderer::destroy() {
    if (g_font) { g_font->Release();  g_font = nullptr; }
    if (pDevice) { pDevice->Release(); pDevice = nullptr; }
    if (pD3D) { pD3D->Release();    pD3D = nullptr; }
    running = false;
}

// ==================== updateSize ====================
void renderer::updateSize() {
    if (!resizePending.load(std::memory_order_acquire)) return;
    if (!g_gameHwnd || !IsWindow(g_gameHwnd)) {
        resizePending.store(false, std::memory_order_release);
        return;
    }

    WindowInfo wi{};
    if (!window_util::GetGameWindowRect(g_gameHwnd, wi)) {
        resizePending.store(false, std::memory_order_release);
        return;
    }

    SetWindowPos(g_overlayHwnd, HWND_TOPMOST,
        wi.x, wi.y, wi.width, wi.height,
        SWP_NOACTIVATE | SWP_SHOWWINDOW);

    WINDOW_W = wi.width;
    WINDOW_H = wi.height;

    resizePending.store(false, std::memory_order_release);
}

// ==================== Draw ====================
namespace renderer {
    namespace draw {

        static inline D3DXVECTOR2 scaleToBackbuffer(D3DXVECTOR2 p) {
            float sx = (WINDOW_W > 0) ? (float)BACKBUFFER_W / (float)WINDOW_W : 1.0f;
            float sy = (WINDOW_H > 0) ? (float)BACKBUFFER_H / (float)WINDOW_H : 1.0f;
            return D3DXVECTOR2(p.x * sx, p.y * sy);
        }

        void line(D3DXVECTOR2 a, D3DXVECTOR2 b, D3DCOLOR color) {
            if (!pDevice) return;
            D3DXVECTOR2 sa = scaleToBackbuffer(a);
            D3DXVECTOR2 sb = scaleToBackbuffer(b);

            struct V { float x, y, z, rhw; D3DCOLOR c; };
            V v[2] = {
                { sa.x, sa.y, 0, 1, color },
                { sb.x, sb.y, 0, 1, color }
            };
            pDevice->SetFVF(D3DFVF_XYZRHW | D3DFVF_DIFFUSE);
            pDevice->DrawPrimitiveUP(D3DPT_LINELIST, 1, v, sizeof(V));
        }

        void box(D3DXVECTOR2 tl, D3DXVECTOR2 br, D3DCOLOR color) {
            line(D3DXVECTOR2(tl.x, tl.y), D3DXVECTOR2(br.x, tl.y), color);
            line(D3DXVECTOR2(br.x, tl.y), D3DXVECTOR2(br.x, br.y), color);
            line(D3DXVECTOR2(br.x, br.y), D3DXVECTOR2(tl.x, br.y), color);
            line(D3DXVECTOR2(tl.x, br.y), D3DXVECTOR2(tl.x, tl.y), color);
        }

        void filled_rect(D3DXVECTOR2 tl, D3DXVECTOR2 br, D3DCOLOR color) {
            if (!pDevice) return;
            D3DXVECTOR2 stl = scaleToBackbuffer(tl);
            D3DXVECTOR2 sbr = scaleToBackbuffer(br);

            struct V { float x, y, z, rhw; D3DCOLOR c; };
            V v[4] = {
                { stl.x, stl.y, 0, 1, color },
                { sbr.x, stl.y, 0, 1, color },
                { stl.x, sbr.y, 0, 1, color },
                { sbr.x, sbr.y, 0, 1, color },
            };
            pDevice->SetFVF(D3DFVF_XYZRHW | D3DFVF_DIFFUSE);
            pDevice->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, v, sizeof(V));
        }

        void circle(D3DXVECTOR2 center, float radius, int segments, D3DCOLOR color) {
            if (!pDevice || segments < 3) return;

            float sx = (WINDOW_W > 0) ? (float)BACKBUFFER_W / (float)WINDOW_W : 1.0f;
            float sy = (WINDOW_H > 0) ? (float)BACKBUFFER_H / (float)WINDOW_H : 1.0f;

            D3DXVECTOR2 scenter(center.x * sx, center.y * sy);
            float sradius = radius * (sx + sy) * 0.5f;

            struct V { float x, y, z, rhw; D3DCOLOR c; };

            for (int i = 0; i < segments; i++) {
                float a1 = (i / (float)segments) * 2.0f * 3.14159265f;
                float a2 = ((i + 1) / (float)segments) * 2.0f * 3.14159265f;

                V v[2] = {
                    { scenter.x + cosf(a1) * sradius, scenter.y + sinf(a1) * sradius, 0, 1, color },
                    { scenter.x + cosf(a2) * sradius, scenter.y + sinf(a2) * sradius, 0, 1, color }
                };
                pDevice->SetFVF(D3DFVF_XYZRHW | D3DFVF_DIFFUSE);
                pDevice->DrawPrimitiveUP(D3DPT_LINELIST, 1, v, sizeof(V));
            }
        }

        void text(D3DXVECTOR2 pos, const std::string& str, D3DCOLOR color, bool centered) {
            if (!g_font || !pDevice) return;

            float sx = (WINDOW_W > 0) ? (float)BACKBUFFER_W / (float)WINDOW_W : 1.0f;
            float sy = (WINDOW_H > 0) ? (float)BACKBUFFER_H / (float)WINDOW_H : 1.0f;

            D3DXVECTOR2 sp = scaleToBackbuffer(pos);

            int textW = (int)(str.size() * 7.5f * sx);
            int textH = (int)(14.0f * sy);

            RECT rc;
            if (centered) {
                rc = { (LONG)(sp.x - textW * 0.5f), (LONG)sp.y,
                       (LONG)(sp.x + textW * 0.5f), (LONG)(sp.y + textH) };
            }
            else {
                rc = { (LONG)sp.x, (LONG)sp.y,
                       (LONG)(sp.x + textW), (LONG)(sp.y + textH) };
            }
            g_font->DrawTextA(nullptr, str.c_str(), -1, &rc, DT_LEFT | DT_NOCLIP, color);
        }

    }
} // namespace renderer::draw