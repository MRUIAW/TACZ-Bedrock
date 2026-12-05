#pragma once

#include <cstdint>

#include "tacz/api/Macro.h"
#include "tacz/api/entity/ReloadState.h"
#include "tacz/api/entity/ShootResult.h"

class LocalPlayer;
class Player;

namespace tacz::api::client::gameplay {

// Mirrors com.tacz.guns.api.client.gameplay.IClientPlayerGunOperator.
// Client-side local player weapon operator; safe no-op / default returns on dedicated servers.
class IClientPlayerGunOperator {
    Player* mPlayer = nullptr;

    explicit constexpr IClientPlayerGunOperator(Player* player) noexcept : mPlayer(player) {}

public:
    [[nodiscard]] static IClientPlayerGunOperator fromLocalPlayer(LocalPlayer& player) noexcept {
        return IClientPlayerGunOperator(reinterpret_cast<Player*>(&player));
    }

    [[nodiscard]] static IClientPlayerGunOperator fromLocalPlayer(LocalPlayer* player) noexcept {
        return IClientPlayerGunOperator(reinterpret_cast<Player*>(player));
    }

    [[nodiscard]] static constexpr IClientPlayerGunOperator fromPlayer(Player* player) noexcept {
        return IClientPlayerGunOperator(player);
    }

    [[nodiscard]] constexpr bool    valid() const noexcept { return mPlayer != nullptr; }
    [[nodiscard]] constexpr Player* getPlayer() const noexcept { return mPlayer; }

    TACZ_API entity::ShootResult shoot() const;
    TACZ_API void                draw() const;
    TACZ_API void                bolt() const;
    TACZ_API void                reload() const;
    TACZ_API void                unloadAmmo() const;
    TACZ_API void                inspect() const;
    TACZ_API void                fireSelect() const;
    TACZ_API void                aim(bool isAim) const;
    TACZ_API void                crawl(bool isCrawl) const;
    TACZ_API void                melee() const;

    TACZ_NDAPI bool                isAim() const;
    TACZ_NDAPI bool                isCrawl() const;
    TACZ_NDAPI float               getClientAimingProgress(float partialTicks = 1.0f) const;
    TACZ_NDAPI int64_t             getClientShootCoolDown() const;
    TACZ_NDAPI entity::ReloadState getClientReloadState() const;
    TACZ_NDAPI float               getClientSprintTimeS() const;
};

} // namespace tacz::api::client::gameplay
