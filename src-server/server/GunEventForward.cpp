#include "server/GunEventForward.h"
#include <algorithm>
#include "ll/api/service/Bedrock.h"
#include "mc/network/ServerNetworkHandler.h"
#include "mc/deps/nbt/CompoundTag.h"
#include "mc/legacy/ActorRuntimeID.h"
#include "mc/world/actor/Actor.h"
#include "mc/world/actor/player/Player.h"
#include "mc/world/item/ItemStack.h"
#include "mc/world/item/SaveContext.h"
#include "mc/world/level/Level.h"

namespace tacz::server::gunevents {
namespace {
// ChunkMap.TrackedEntity.updatePlayer (1.20.1): min(player tracking range 32 * 16, viewDistance * 16) with
// ChunkMap.setViewDistance's clamp(view-distance, 2, 32). Bedrock's server.properties view-distance is
// ServerNetworkHandler.mMaxChunkRadius; there is no entity-broadcast-range-percentage (100 %).
double trackingRange(Player const& viewer) {
    auto handler = ll::service::getServerNetworkHandler();
    int chunks = handler ? static_cast<int>(handler->mMaxChunkRadius) : static_cast<int>(viewer.mChunkRadius);
    return std::min(32 * 16, std::clamp(chunks, 2, 32) * 16);
}
} // namespace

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
        // Horizontal distance only, as Java (vec3.x * vec3.x + vec3.z * vec3.z).
        auto const op = other.getPosition();
        double const range = trackingRange(other);
        double const dx = op.x - pos.x, dz = op.z - pos.z;
        if (dx * dx + dz * dz <= range * range) packet.sendTo(other);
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
