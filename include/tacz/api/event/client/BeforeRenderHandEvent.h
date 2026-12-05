#pragma once

#include <optional>

#include "ll/api/event/Event.h"

#include "tacz/api/Macro.h"
#include "tacz/api/ResourceLocation.h"

class LocalPlayer;
class ItemStack;

namespace tacz::api::event::client {

// Mirrors com.tacz.guns.api.client.event.BeforeRenderHandEvent (not cancellable).
// Fired on the client every first-person hand render, before the hands are drawn
// (ItemInHandRendererMixin, renderHandsWithItems HEAD).
class BeforeRenderHandEvent final : public ll::event::Event {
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
};

} // namespace tacz::api::event::client
