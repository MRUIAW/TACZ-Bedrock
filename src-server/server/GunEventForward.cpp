#include "server/GunEventForward.h"
#include "mc/deps/nbt/CompoundTag.h"
#include "mc/legacy/ActorRuntimeID.h"
#include "mc/world/actor/Actor.h"
#include "mc/world/actor/player/Player.h"
#include "mc/world/item/ItemStack.h"
#include "mc/world/item/SaveContext.h"
#include "mc/world/level/Level.h"

namespace tacz::server::gunevents {

std::string encodeItem(ItemStack const& item) {
    if (item.isNull()) return {};
    auto saved = item.save(SaveContext{});
    if (!saved) return {};
    auto bytes = saved->toBinaryNbt();
    return bytes.size() <= net::MaxForwardedItemBytes ? bytes : std::string{};
}

void forward(net::GunEventKind kind, Actor const& shooter, ItemStack const& current, ItemStack const* previous, bool self) {
    net::GunEventPacket packet{kind, shooter.getRuntimeID().rawID, previous ? encodeItem(*previous) : std::string{},
        encodeItem(current)};
    auto const dimension = shooter.getDimensionId();
    auto const pos = shooter.getPosition();
    shooter.getLevel().forEachPlayer([&](Player& other) {
        if (&other == &shooter) {
            if (self) packet.sendTo(other);
            return true;
        }
        if (other.getDimensionId() != dimension) return true;
        auto const op = other.getPosition();
        double const range = static_cast<double>(other.mChunkRadius) * 16.0;
        double const dx = op.x - pos.x, dy = op.y - pos.y, dz = op.z - pos.z;
        if (dx * dx + dy * dy + dz * dz <= range * range) packet.sendTo(other);
        return true;
    });
}

void forwardHit(bool kill, Actor const* bullet, Actor const& entity, Actor const* attacker, std::string gunId,
    std::string gunDisplayId, float amount, bool headshot, float headshotMultiplier) {
    net::GunHitEventPacket packet;
    packet.kill = kill;
    packet.bullet = bullet ? bullet->getRuntimeID().rawID : 0;
    packet.entity = entity.getRuntimeID().rawID;
    packet.attacker = attacker ? attacker->getRuntimeID().rawID : 0;
    packet.gunId = std::move(gunId);
    packet.gunDisplayId = std::move(gunDisplayId);
    packet.amount = amount;
    packet.headshot = headshot;
    packet.headshotMultiplier = headshotMultiplier;
    packet.valid = true;
    auto const dimension = entity.getDimensionId();
    entity.getLevel().forEachPlayer([&](Player& other) {
        if (other.getDimensionId() == dimension) packet.sendTo(other);
        return true;
    });
}

} // namespace tacz::server::gunevents
