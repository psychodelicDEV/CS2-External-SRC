#pragma once

#include <vector>
#include <atomic>
#include <cstdint>
#include "../renderer/renderer.h"
#include "../SDK/client_dll.hpp"
#include "../SDK/offsets.hpp"
#include "../math/vector.h"
#include "../memory/memory.h"

struct EspEntity2D {
    D3DXVECTOR2 topLeft;
    D3DXVECTOR2 bottomRight;
    int         health;
    char        name[32];
    float       _pad;
};

struct viewMatrix {
    float m[16];
};

inline bool TeamEsp = false;

namespace esp {
    inline std::vector<EspEntity2D> bufA;
    inline std::vector<EspEntity2D> bufB;
    inline EspEntity2D* front = nullptr;
    inline std::atomic<size_t>      frontCount{ 0 };

    inline uintptr_t modBase = 0;
    inline uintptr_t cachedEntityList = 0;
    inline uintptr_t cachedLocalController = 0;
    inline bool      running = true;

    void update();       // NOVO: lê memória (era o loop())
    void frame();        // renderiza
    void render();
    bool w2s(const vec3& world, vec2& screen, const float m[16]);
}