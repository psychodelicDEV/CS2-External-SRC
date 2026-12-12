#include "visible.h"
#include "../SDK/client_dll.hpp"
#include "../SDK/offsets.hpp"
#include "../memory/memory.h"
#include "../math/vector.h"
#include <cmath>

namespace visible {

    bool IsVisible(uintptr_t enemyPawn, uintptr_t localPawn, uintptr_t modBase) {
        if (!enemyPawn || !localPawn) return false;

        // ============ 1. VIDA ============
        uint8_t lifeState = memory::Read<uint8_t>(enemyPawn +
            cs2_dumper::schemas::client_dll::C_BaseEntity::m_lifeState);
        if (lifeState != 0) return false;

        // ============ 2. SPOTTED ============
        uintptr_t spottedState = enemyPawn +
            cs2_dumper::schemas::client_dll::C_CSPlayerPawn::m_entitySpottedState;

        bool spotted = memory::Read<bool>(spottedState +
            cs2_dumper::schemas::client_dll::EntitySpottedState_t::m_bSpotted);

        uint32_t spottedByMask[2] = { 0, 0 };
        memory::ReadArray(spottedState +
            cs2_dumper::schemas::client_dll::EntitySpottedState_t::m_bSpottedByMask,
            spottedByMask, sizeof(spottedByMask));

        // Se nem spotted nem mascarado, considera escondido
        if (!spotted && spottedByMask[0] == 0 && spottedByMask[1] == 0)
            return false;

        // ============ 3. DISTÂNCIA ============
        vec3 localOrigin = memory::Read<vec3>(localPawn +
            cs2_dumper::schemas::client_dll::C_BasePlayerPawn::m_vOldOrigin);
        vec3 enemyOrigin = memory::Read<vec3>(enemyPawn +
            cs2_dumper::schemas::client_dll::C_BasePlayerPawn::m_vOldOrigin);

        float dx = enemyOrigin.x - localOrigin.x;
        float dy = enemyOrigin.y - localOrigin.y;
        float dz = enemyOrigin.z - localOrigin.z;
        float distSq = dx * dx + dy * dy + dz * dz;

        if (distSq > 5000.0f * 5000.0f) return false;

        return true;
    }
}