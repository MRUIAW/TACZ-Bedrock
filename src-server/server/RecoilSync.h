#pragma once
#include <cstdint>
#include <optional>
#include "gun/RecoilMotionPacket.h"
class Player;
class Packet;
class Vec3;
namespace tacz::server::recoilsync {
bool setEnabled(bool value);
std::optional<uint64_t> arm(Player& player);
void call(Player& player, uint64_t shot, Vec3 const& requested, Vec3 const& afterLerp, Vec3 const& afterSend,
    char const* explicitPacket, std::optional<gun::recoilmotion::TickSelection> const& packetTick);
void sent(Player const& player, Packet const& packet);
void tick(Player& player);
void received(Player const& player, uint64_t inputTick);
void erase(Player const& player);
void clear();
}
