#pragma once

#include "ll/api/event/Event.h"

#include "tacz/api/Macro.h"

class LocalPlayer;

namespace tacz::api::event::client {

// Mirrors com.tacz.guns.api.client.event.SwapItemWithOffHand.
class SwapItemWithOffHand final : public ll::event::Event {
    LocalPlayer* mPlayer;

public:
    TACZ_API explicit SwapItemWithOffHand(LocalPlayer* player);

    [[nodiscard]] LocalPlayer* getPlayer() const noexcept { return mPlayer; }
};

} // namespace tacz::api::event::client
