#include "esp.h"
#include "aimbot.h"
#include <chrono>
#include <thread>
#include <cmath>
#include <cstring>

// ==================== w2s rapido ====================
static inline bool w2s_fast(const vec3& world, vec2& screen,
    const float* __restrict m) {
    float cx = world.x * m[0] + world.y * m[1] + world.z * m[2] + m[3];
    float cy = world.x * m[4] + world.y * m[5] + world.z * m[6] + m[7];
    float cw = world.x * m[12] + world.y * m[13] + world.z * m[14] + m[15];

    if (cw < 0.01f) return false;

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

// ==================== UPDATE (lê memória) ====================
void esp::update() {
    if (!cachedEntityList) {
        cachedEntityList = memory::Read<uintptr_t>(
            modBase + cs2_dumper::offsets::client_dll::dwEntityList);
        if (!cachedEntityList) return;
    }
    uintptr_t entityList = cachedEntityList;

    viewMatrix vm;
    memory::ReadBlock(modBase + cs2_dumper::offsets::client_dll::dwViewMatrix,
        vm.m, sizeof(vm.m));

    uintptr_t LocalPlayerController = memory::Read<uintptr_t>(
        modBase + cs2_dumper::offsets::client_dll::dwLocalPlayerController);

    static int       localTeam = -1;
    static uintptr_t lastLocalController = 0;

    if (LocalPlayerController != lastLocalController) {
        if (LocalPlayerController) {
            localTeam = memory::Read<int>(LocalPlayerController +
                cs2_dumper::schemas::client_dll::C_BaseEntity::m_iTeamNum);
        }
        lastLocalController = LocalPlayerController;
    }

    uintptr_t localPawn = memory::Read<uintptr_t>(
        modBase + cs2_dumper::offsets::client_dll::dwLocalPlayerPawn);
    vec3 localOrigin{ 0, 0, 0 };
    if (localPawn) {
        localOrigin = memory::Read<vec3>(localPawn +
            cs2_dumper::schemas::client_dll::C_BasePlayerPawn::m_vOldOrigin);
    }

    std::vector<EspEntity2D> localBuf;
    localBuf.reserve(64);

    for (int i = 1; i < 64; i++) {
        uintptr_t listEntry = memory::Read<uintptr_t>(
            entityList + (8 * (i & 0x7FFF) >> 9) + 16);
        if (!listEntry) continue;

        uintptr_t playerController = memory::Read<uintptr_t>(
            listEntry + 112 * (i & 0xFF));
        if (!playerController || playerController == LocalPlayerController)
            continue;

        uint32_t playerPawnHandle = memory::Read<uint32_t>(playerController +
            cs2_dumper::schemas::client_dll::CCSPlayerController::m_hPlayerPawn);
        if (!playerPawnHandle || playerPawnHandle == 0xFFFFFFFF) continue;

        uintptr_t listEntry2 = memory::Read<uintptr_t>(
            entityList + 0x8 * ((playerPawnHandle & 0x7FFF) >> 9) + 16);
        if (!listEntry2) continue;

        uintptr_t entity = memory::Read<uintptr_t>(
            listEntry2 + 112 * (playerPawnHandle & 0x1FF));
        if (!entity) continue;

        int entityTeam = memory::Read<int>(entity +
            cs2_dumper::schemas::client_dll::C_BaseEntity::m_iTeamNum);
        if (!TeamEsp && entityTeam == localTeam) continue;

        int entityHealth = memory::Read<int>(entity +
            cs2_dumper::schemas::client_dll::C_BaseEntity::m_iHealth);
        if (entityHealth <= 0) continue;

        EspEntity2D out{};
        out.health = entityHealth;

        uintptr_t nameAddr = playerController +
            cs2_dumper::schemas::client_dll::CBasePlayerController::m_iszPlayerName;
        memory::ReadBlock(nameAddr, out.name, sizeof(out.name) - 1);
        out.name[sizeof(out.name) - 1] = '\0';

        uintptr_t gameSceneNode = memory::Read<uintptr_t>(entity +
            cs2_dumper::schemas::client_dll::C_BaseEntity::m_pGameSceneNode);
        if (!gameSceneNode) continue;

        vec3 feet3D = memory::Read<vec3>(gameSceneNode +
            cs2_dumper::schemas::client_dll::CGameSceneNode::m_vecAbsOrigin);

        float ddx = feet3D.x - localOrigin.x;
        float ddy = feet3D.y - localOrigin.y;
        float ddz = feet3D.z - localOrigin.z;
        if (ddx * ddx + ddy * ddy + ddz * ddz > 3000.0f * 3000.0f) continue;

        constexpr float PLAYER_HEIGHT = 72.0f;
        vec3 head3D = { feet3D.x, feet3D.y, feet3D.z + PLAYER_HEIGHT };

        vec2 feet2D, head2D;
        if (!w2s_fast(feet3D, feet2D, vm.m)) continue;
        if (!w2s_fast(head3D, head2D, vm.m)) continue;

        float height = fabsf(feet2D.y - head2D.y);
        if (height < 4.0f || height > 2000.0f) continue;

        float halfWidth = height * 0.32f;

        out.topLeft = { head2D.x - halfWidth, head2D.y };
        out.bottomRight = { head2D.x + halfWidth, feet2D.y };

        if (out.bottomRight.x < 0 || out.topLeft.x >(float)WINDOW_W) continue;
        if (out.bottomRight.y < 0 || out.topLeft.y >(float)WINDOW_H) continue;

        localBuf.push_back(out);
    }

    size_t n = localBuf.size();
    if (bufB.size() < n) bufB.resize(n);
    if (n) std::memcpy(bufB.data(), localBuf.data(), n * sizeof(EspEntity2D));

    std::swap(bufA, bufB);
    front = bufA.data();
    frontCount.store(n, std::memory_order_release);
}

// ==================== Render ====================
void esp::render() {
    size_t       count = frontCount.load(std::memory_order_acquire);
    EspEntity2D* ents = front;

    renderer::draw::text(D3DXVECTOR2(10.0f, 15.0f),
        "Overlay Ativo - External MOD",
        D3DCOLOR_XRGB(255, 255, 255), false);

    if (!ents) return;

    for (size_t i = 0; i < count; i++) {
        const EspEntity2D& ent = ents[i];

        renderer::draw::box(ent.topLeft, ent.bottomRight,
            D3DCOLOR_XRGB(255, 255, 255));

        float boxWidth = ent.bottomRight.x - ent.topLeft.x;
        float cX = ent.topLeft.x + (boxWidth * 0.5f);

        D3DXVECTOR2 namePos(cX, ent.topLeft.y - 16.0f);
        D3DXVECTOR2 healthPos(cX, ent.bottomRight.y + 2.0f);

        renderer::draw::text(namePos, ent.name,
            D3DCOLOR_XRGB(255, 255, 255), true);
        renderer::draw::text(healthPos, "HP: " + std::to_string(ent.health),
            D3DCOLOR_XRGB(255, 255, 255), true);

        constexpr float barWidth = 3.0f;
        constexpr float gap = 2.0f;
        float boxHeight = ent.bottomRight.y - ent.topLeft.y;

        if (boxHeight > 4.0f && ent.health > 0) {
            float barLeft = ent.topLeft.x - barWidth - gap;
            float barRight = ent.topLeft.x - gap;
            float barTop = ent.topLeft.y;
            float barBottom = ent.bottomRight.y;

            renderer::draw::filled_rect(
                D3DXVECTOR2(barLeft, barTop),
                D3DXVECTOR2(barRight, barBottom),
                D3DCOLOR_ARGB(180, 0, 0, 0));

            float clampedHealth = ent.health > 100 ? 100.0f :
                ent.health < 0 ? 0.0f :
                (float)ent.health;

            float filledH = (clampedHealth * 0.01f) * (barBottom - barTop);
            float filledTop = barBottom - filledH;

            D3DCOLOR fillColor;
            if (clampedHealth > 80.0f) fillColor = D3DCOLOR_XRGB(0, 255, 0);
            else if (clampedHealth > 40.0f) fillColor = D3DCOLOR_XRGB(255, 255, 0);
            else                            fillColor = D3DCOLOR_XRGB(255, 0, 0);

            renderer::draw::filled_rect(
                D3DXVECTOR2(barLeft, filledTop),
                D3DXVECTOR2(barRight, barBottom),
                fillColor);
        }
    }
}

// ==================== Frame ====================
void esp::frame() {
    if (!renderer::pDevice) return;

    renderer::pDevice->Clear(0, NULL, D3DCLEAR_TARGET, D3DCOLOR_XRGB(0, 0, 0), 1.0f, 0);
    if (FAILED(renderer::pDevice->BeginScene())) {
        renderer::pDevice->Present(0, 0, 0, 0);
        return;
    }

    aimbot::render();
    esp::render();

    renderer::pDevice->EndScene();
    renderer::pDevice->Present(0, 0, 0, 0);
}

bool esp::w2s(const vec3& world, vec2& screen, const float m[16]) {
    return w2s_fast(world, screen, m);
}