#pragma once

// Java NetworkHandler.sendToTrackingEntity / sendToTrackingEntityAndSelf / sendToDimension for the
// ServerMessageGun* event forwards. Call after the SERVER event was published and not cancelled.

#include <cstdint>
#include <string>
#include "net/GunEventPackets.h"

class Actor;
class ItemStack;

namespace tacz::server::gunevents {

std::string encodeItem(ItemStack const& item);
// Players tracking `shooter` (same dimension, within their view distance); `self` also sends to the shooter.
void forward(net::GunEventKind kind, Actor const& shooter, ItemStack const& current, ItemStack const* previous = nullptr,
    bool self = false);
// ServerMessageGunHurt / ServerMessageGunKill to every player in the entity's dimension.
void forwardHit(bool kill, Actor const* bullet, Actor const& entity, Actor const* attacker, std::string gunId,
    std::string gunDisplayId, float amount, bool headshot, float headshotMultiplier);

} // namespace tacz::server::gunevents
