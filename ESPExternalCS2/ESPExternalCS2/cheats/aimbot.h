#pragma once

#include <cstdint>
#include <Windows.h>
#include "../SDK/client_dll.hpp"
#include "../SDK/offsets.hpp"
#include "../math/vector.h"
#include "../memory/memory.h"
#include "../renderer/renderer.h"

namespace aimbot {

    inline float    fov = 150.0f;
    inline bool     enabled = true;
    inline float    smoothness = 8.0f;
    inline bool     visibleCheck = true;
    inline bool     drawFov = true;
    inline int      aimKey = VK_CONTROL;
    inline uintptr_t modBase = 0;

    float distance(vec3 p1, vec3 p2);
    void  frame();
    void  render();

    inline float getFOV() { return fov; }
    inline void  setFOV(float v) {
        fov = (v < 10.0f) ? 10.0f : (v > 360.0f ? 360.0f : v);
    }
    inline void toggle() { enabled = !enabled; }
}