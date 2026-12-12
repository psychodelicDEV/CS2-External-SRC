#include "aimbot.h"
#include "visible.h"
#include <cmath>
#include <cfloat>
#include <algorithm>
#include <cstring>

// ==================== Cor RGB animada ====================
static float g_hue = 0.0f;

static D3DCOLOR HSVToRGB(float h, float s, float v) {
    int   i = (int)(h * 6);
    float f = h * 6 - i;
    float p = v * (1 - s);
    float q = v * (1 - f * s);
    float t = v * (1 - (1 - f) * s);

    float r = 0, g = 0, b = 0;
    switch (i % 6) {
    case 0: r = v; g = t; b = p; break;
    case 1: r = q; g = v; b = p; break;
    case 2: r = p; g = v; b = t; break;
    case 3: r = p; g = q; b = v; break;
    case 4: r = t; g = p; b = v; break;
    case 5: r = v; g = p; b = q; break;
    }
    return D3DCOLOR_ARGB(255, (int)(r * 255), (int)(g * 255), (int)(b * 255));
}

float aimbot::distance(vec3 p1, vec3 p2) {
    float dx = p1.x - p2.x;
    float dy = p1.y - p2.y;
    float dz = p1.z - p2.z;
    return sqrtf(dx * dx + dy * dy + dz * dz);
}

static inline bool w2s_aim(const vec3& world, vec2& screen,
    const float* __restrict m) {
    float cx = world.x * m[0] + world.y * m[1] + world.z * m[2] + m[3];
    float cy = world.x * m[4] + world.y * m[5] + world.z * m[6] + m[7];
    float cw = world.x * m[12] + world.y * m[13] + world.z * m[14] + m[15];

    if (cw < 0.1f) return false;

    float inv = 1.0f / cw;
    float nx = cx * inv;
    float ny = cy * inv;

    screen.x = (WINDOW_W * 0.5f) + (nx * WINDOW_W * 0.5f);
    screen.y = (WINDOW_H * 0.5f) - (ny * WINDOW_H * 0.5f);

    uint32_t bx, by;
    std::memcpy(&bx, &screen.x, 4);
    std::memcpy(&by, &screen.y, 4);
    if (((bx & 0x7F800000) == 0x7F800000) && (bx & 0x007FFFFF)) return false;
    if (((by & 0x7F800000) == 0x7F800000) && (by & 0x007FFFFF)) return false;

    return true;
}

void aimbot::frame() {
    if (!enabled) return;

    uintptr_t entityList = memory::Read<uintptr_t>(
        modBase + cs2_dumper::offsets::client_dll::dwEntityList);
    if (!entityList) return;

    uintptr_t localPlayerPawn = memory::Read<uintptr_t>(
        modBase + cs2_dumper::offsets::client_dll::dwLocalPlayerPawn);
    if (!localPlayerPawn) return;

    int localTeam = memory::Read<int>(localPlayerPawn +
        cs2_dumper::schemas::client_dll::C_BaseEntity::m_iTeamNum);

    vec3 localOrigin = memory::Read<vec3>(localPlayerPawn +
        cs2_dumper::schemas::client_dll::C_BasePlayerPawn::m_vOldOrigin);
    vec3 localViewOffset = memory::Read<vec3>(localPlayerPawn +
        cs2_dumper::schemas::client_dll::C_BaseModelEntity::m_vecViewOffset);
    vec3 localEyePos = { localOrigin.x,
                         localOrigin.y,
                         localOrigin.z + localViewOffset.z };

    float vm[16];
    memory::ReadBlock(modBase + cs2_dumper::offsets::client_dll::dwViewMatrix,
        vm, sizeof(vm));

    const float centerX = WINDOW_W * 0.5f;
    const float centerY = WINDOW_H * 0.5f;

    float bestScore = FLT_MAX;
    bool  found = false;
    vec3  bestEnemyPos = { 0, 0, 0 };
    float bestDistance = 0;

    for (int i = 1; i < 64; i++) {
        uintptr_t listEntry = memory::Read<uintptr_t>(
            entityList + (8 * (i & 0x7FFF) >> 9) + 16);
        if (!listEntry) continue;

        uintptr_t controller = memory::Read<uintptr_t>(
            listEntry + 112 * (i & 0x1FF));
        if (!controller) continue;

        uint32_t pawnHandle = memory::Read<uint32_t>(controller +
            cs2_dumper::schemas::client_dll::CCSPlayerController::m_hPlayerPawn);
        if (!pawnHandle || pawnHandle == 0xFFFFFFFF) continue;

        uintptr_t listEntry2 = memory::Read<uintptr_t>(
            entityList + 0x8 * ((pawnHandle & 0x7FFF) >> 9) + 16);
        if (!listEntry2) continue;

        uintptr_t pawn = memory::Read<uintptr_t>(
            listEntry2 + 112 * (pawnHandle & 0x1FF));
        if (!pawn) continue;

        int team = memory::Read<int>(pawn +
            cs2_dumper::schemas::client_dll::C_BaseEntity::m_iTeamNum);
        if (team == localTeam) continue;

        int health = memory::Read<int>(pawn +
            cs2_dumper::schemas::client_dll::C_BaseEntity::m_iHealth);
        if (health <= 0 || health > 100) continue;

        vec3 enemyOrigin = memory::Read<vec3>(pawn +
            cs2_dumper::schemas::client_dll::C_BasePlayerPawn::m_vOldOrigin);
        vec3 enemyViewOffset = memory::Read<vec3>(pawn +
            cs2_dumper::schemas::client_dll::C_BaseModelEntity::m_vecViewOffset);
        vec3 enemyEyePos = { enemyOrigin.x,
                             enemyOrigin.y,
                             enemyOrigin.z + enemyViewOffset.z };

        // ============ VISIBLE CHECK ============
        if (visibleCheck) {
            if (!visible::IsVisible(pawn, localPlayerPawn, modBase))
                continue;
        }

        vec2 screenPos;
        if (!w2s_aim(enemyEyePos, screenPos, vm)) continue;

        float dx = screenPos.x - centerX;
        float dy = screenPos.y - centerY;
        float screenDist = sqrtf(dx * dx + dy * dy);
        if (screenDist > fov) continue;

        float realDist = distance(localEyePos, enemyEyePos);
        float score = (screenDist / fov) * 0.6f + (realDist / 5000.0f) * 0.4f;

        if (score < bestScore) {
            bestScore = score;
            bestEnemyPos = enemyEyePos;
            bestDistance = realDist;
            found = true;
        }
    }

    if (!found) return;

    vec3 relative = (bestEnemyPos - localEyePos).RelativeAngle();
    vec3 current = memory::Read<vec3>(
        modBase + cs2_dumper::offsets::client_dll::dwViewAngles);

    float deltaX = relative.x - current.x;
    float deltaY = relative.y - current.y;

    while (deltaY > 180.0f) deltaY -= 360.0f;
    while (deltaY < -180.0f) deltaY += 360.0f;
    while (deltaX > 180.0f) deltaX -= 360.0f;
    while (deltaX < -180.0f) deltaX += 360.0f;

#define OFFSET_AIM_PUNCH 0x13E0
    vec3 punch = memory::Read<vec3>(localPlayerPawn + OFFSET_AIM_PUNCH);
    if (fabs(punch.x) < 15.0f && fabs(punch.y) < 15.0f && fabs(punch.z) < 15.0f) {
        deltaX -= punch.x * 1.8f;
        deltaY -= punch.y * 1.8f;
    }

    float smooth = smoothness;
    if (bestDistance > 3000.0f) smooth += 8.0f;
    else if (bestDistance > 1500.0f) smooth += 4.0f;
    else if (bestDistance < 300.0f) smooth -= 2.0f;
    smooth = std::clamp(smooth, 2.0f, 25.0f);

    vec3 newAngles;
    newAngles.x = current.x + (deltaX / smooth);
    newAngles.y = current.y + (deltaY / smooth);
    newAngles.z = 0.0f;

    newAngles.x = std::clamp(newAngles.x, -89.0f, 89.0f);
    while (newAngles.y > 180.0f) newAngles.y -= 360.0f;
    while (newAngles.y < -180.0f) newAngles.y += 360.0f;

    memory::Write<vec3>(modBase + cs2_dumper::offsets::client_dll::dwViewAngles,
        newAngles);
}

void aimbot::render() {
    if (!enabled || !drawFov) return;

    g_hue += 0.004f;
    if (g_hue > 1.0f) g_hue -= 1.0f;

    D3DCOLOR color = HSVToRGB(g_hue, 1.0f, 1.0f);

    const float centerX = WINDOW_W * 0.5f;
    const float centerY = WINDOW_H * 0.5f;

    renderer::draw::circle(
        D3DXVECTOR2(centerX, centerY),
        aimbot::getFOV(),
        80,
        color);
}