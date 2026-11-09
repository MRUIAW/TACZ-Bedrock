#pragma once
#include "ll/api/event/Cancellable.h"
#include "gun/Melee.h"
#include <string>

namespace tacz::events {
// Synchronous project event, no native hook or retained Actor/ItemStack pointer.
// Mirrors Java's cancellable CLIENT/SERVER GunMeleeEvent dispatch boundary.
class GunMeleeEvent final : public ll::event::Cancellable<ll::event::Event> {
public:
    int64_t actor;
    std::string gunId;
    gun::melee::Source source;
    bool server;
    GunMeleeEvent(int64_t owner,std::string id,gun::melee::Source selected,bool authority)
        :actor(owner),gunId(std::move(id)),source(selected),server(authority) {}
};
}
