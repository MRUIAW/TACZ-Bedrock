#include <algorithm>
#include <cstddef>
#include <cstring>

#include "ll/api/service/Bedrock.h"
#include "ll/api/service/TargetedBedrock.h"
#include "mc/client/game/ClientInstance.h"
#include "mc/client/player/LocalPlayer.h"
#include "mc/legacy/ActorRuntimeID.h"
#include "mc/world/actor/Actor.h"
#include "mc/world/item/ItemStack.h"

#include "client/gameplay/ClientShooter.h"
#include "gun/Reload.h"
#include "mod/TaczMod.h"
#include "nbt/GunItem.h"
#include "pack/GunPackLoader.h"

// Model-mod bridge: YsmBedrock replaces the player skeleton and plays the
// tac:* clips a model ships, so it needs the held gun's animation type and the
// shooter's aim/reload/fire state. The surface is plain C so the other mod can
// resolve it with GetProcAddress and degrade cleanly when this build is absent.
//
// Contract (version 1):
//   tacz_bedrock_api_version() -> int, currently 1
//   tacz_bedrock_gun_state(actor, type, capacity, aim, reloading, fireCooldownMs)
//     1  actor holds a gun from a loaded pack; outputs are filled
//     0  no actor, no gun, or the gun's pack is not loaded; outputs untouched
//   `type` is the pack index type ("rifle", "pistol", ...), NUL terminated.
//   `aim` is the synced 0..1 aiming progress for that actor, `reloading` is 1
//   while the local player reloads, and `fireCooldownMs` stays positive briefly
//   after a shot. Third person only: nothing here touches first-person arms.
extern "C" {
__declspec(dllexport) int tacz_bedrock_api_version() { return 1; }

__declspec(dllexport) int tacz_bedrock_gun_state(
    void*  actorPointer,
    char*  type,
    int    typeCapacity,
    float* aim,
    int*   reloading,
    int*   fireCooldownMs
) {
    if (!actorPointer) return 0;
    auto& actor = *static_cast<Actor*>(actorPointer);
    auto  gun   = tacz::nbt::readGun(actor.getCarriedItem());
    if (!gun) return 0;
    auto const& packs = tacz::TaczMod::getInstance().gunPacks();
    auto const* entry = packs.gun(gun->gunId);
    if (!entry) return 0;

    if (type && typeCapacity > 0) {
        auto const& name = entry->index.type;
        auto const  size = std::min(name.size(), static_cast<std::size_t>(typeCapacity) - 1u);
        if (size) std::memcpy(type, name.data(), size);
        type[size] = '\0';
    }

    auto client = ll::service::getClientInstance();
    bool local  = client && client->getLocalPlayer() == &actor;
    if (aim) *aim = local ? tacz::client::shooter::syncedAimingProgress()
                          : tacz::client::shooter::syncedAimingProgress(actor.getRuntimeID().rawID);
    if (reloading) {
        *reloading = local && tacz::client::shooter::reloadState() != tacz::gun::ReloadStateType::NotReloading
                       ? 1
                       : 0;
    }
    if (fireCooldownMs) {
        *fireCooldownMs = 0;
        if (local) {
            auto timing = tacz::client::shooter::animationTiming();
            *fireCooldownMs = static_cast<int>(std::clamp<std::int64_t>(timing.cooldown, 0, 1000));
        }
    }
    return 1;
}
}
