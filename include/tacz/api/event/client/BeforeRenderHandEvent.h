#pragma once

#include <optional>

#include "ll/api/event/Cancellable.h"
#include "ll/api/event/Event.h"

#include "tacz/api/Macro.h"
#include "tacz/api/ResourceLocation.h"

class LocalPlayer;
class ItemStack;

namespace tacz::api::event::client {

// Mirrors com.tacz.guns.api.client.event.BeforeRenderHandEvent (cancellable).
// Fired on the client before TaCZ renders a first-person gun in hand.
// Cancelling this event skips TaCZ's custom first-person gun render pass for the current frame.
class BeforeRenderHandEvent final : public ll::event::Cancellable<ll::event::Event> {
    LocalPlayer*                    mPlayer;
    ItemStack const*                mGunItemStack;
    std::optional<ResourceLocation> mGunId;

public:
    TACZ_API BeforeRenderHandEvent(
        LocalPlayer*                    player,
        ItemStack const*                gunItemStack,
        std::optional<ResourceLocation> gunId
    );

    [[nodiscard]] LocalPlayer*                           getPlayer() const noexcept { return mPlayer; }
    [[nodiscard]] ItemStack const*                       getGunItemStack() const noexcept { return mGunItemStack; }
    [[nodiscard]] std::optional<ResourceLocation> const& getGunId() const noexcept { return mGunId; }

    [[nodiscard]] bool isCanceled() { return isCancelled(); }
    void               setCanceled(bool canceled) { setCancelled(canceled); }
};

} // namespace tacz::api::event::client
