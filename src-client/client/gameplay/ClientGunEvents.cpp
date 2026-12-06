#include <memory>
#include <optional>
#include <string>
#include "ll/api/event/EventBus.h"
#include "ll/api/network/packet/Packet.h"
#include "ll/api/service/TargetedBedrock.h"
#include "ll/api/thread/ClientThreadExecutor.h"
#include "mc/client/game/ClientInstance.h"
#include "mc/client/multiplayer/ClientLevel.h"
#include "mc/deps/nbt/CompoundTag.h"
#include "mc/legacy/ActorRuntimeID.h"
#include "mc/world/actor/Actor.h"
#include "mc/world/actor/ActorCategory.h"
#include "mc/world/item/ItemStack.h"
#include "mc/world/level/Level.h"
#include "client/gameplay/ClientItemStack.h"
#include "client/gameplay/ClientShooter.h"
#include "net/GunEventPackets.h"
#include "tacz/api/DefaultAssets.h"
#include "tacz/api/ResourceLocation.h"
#include "tacz/api/event/common/EntityHurtByGunEvent.h"
#include "tacz/api/event/common/EntityKillByGunEvent.h"
#include "tacz/api/event/common/GunDrawEvent.h"
#include "tacz/api/event/common/GunFinishReloadEvent.h"
#include "tacz/api/event/common/GunFireEvent.h"
#include "tacz/api/event/common/GunFirePostEvent.h"
#include "tacz/api/event/common/GunFireSelectEvent.h"
#include "tacz/api/event/common/GunMeleeEvent.h"
#include "tacz/api/event/common/GunReloadEvent.h"
#include "tacz/api/event/common/GunShootEvent.h"

// network/message/event/ServerMessageGun*.doClientEvent: republish the forwarded events as CLIENT.
namespace tacz::client::gunevents {
namespace {

namespace ev = api::event::common;
using api::LogicalSide;

ItemStack decodeItem(std::string const& bytes) { return stackFromSavedNbt(bytes); }

Level* clientLevel() {
    auto client = ll::service::getClientInstance();
    if (!client || !shooter::ownsClient(&*client)) return nullptr;
    return client->getLevel();
}

Actor* entityOf(Level& level, uint64_t runtimeId) {
    return runtimeId ? level.getRuntimeEntity(ActorRuntimeID{runtimeId}, false) : nullptr;
}
bool living(Actor const* actor) { return actor && actor->hasCategory(ActorCategory::Mob); }

template <class Event, class... Args>
void post(Args&&... args) {
    Event event{std::forward<Args>(args)...};
    ll::event::EventBus::getInstance().publish(event);
}

void dispatch(net::GunEventPacket const& packet) {
    auto* level = clientLevel();
    if (!level) return;
    auto* shooter = entityOf(*level, packet.shooter);
    if (!living(shooter)) return; // level.getEntity(id) instanceof LivingEntity
    auto const current = decodeItem(packet.current);
    switch (packet.kind) {
    case net::GunEventKind::Draw: {
        auto const previous = decodeItem(packet.previous);
        post<ev::GunDrawEvent>(*shooter, previous, current, LogicalSide::CLIENT);
        break;
    }
    case net::GunEventKind::FinishReload: post<ev::GunFinishReloadEvent>(*shooter, current, LogicalSide::CLIENT); break;
    case net::GunEventKind::Fire: post<ev::GunFireEvent>(*shooter, current, LogicalSide::CLIENT); break;
    case net::GunEventKind::FirePost: post<ev::GunFirePostEvent>(*shooter, current, LogicalSide::CLIENT); break;
    case net::GunEventKind::FireSelect: post<ev::GunFireSelectEvent>(*shooter, current, LogicalSide::CLIENT); break;
    case net::GunEventKind::Melee: post<ev::GunMeleeEvent>(*shooter, current, LogicalSide::CLIENT); break;
    case net::GunEventKind::Reload: post<ev::GunReloadEvent>(*shooter, current, LogicalSide::CLIENT); break;
    case net::GunEventKind::Shoot: post<ev::GunShootEvent>(*shooter, current, LogicalSide::CLIENT); break;
    default: break;
    }
}

void dispatchHit(net::GunHitEventPacket const& packet) {
    auto* level = clientLevel();
    if (!level) return;
    auto* bullet = entityOf(*level, packet.bullet);
    auto* entity = entityOf(*level, packet.entity);
    auto* attacker = entityOf(*level, packet.attacker);
    if (!living(attacker)) attacker = nullptr;
    auto gunId = api::ResourceLocation::parse(packet.gunId).value_or(api::ResourceLocation{});
    auto displayId = api::ResourceLocation::parse(packet.gunDisplayId).value_or(api::DefaultAssets::defaultGunDisplayId());
    if (packet.kill) {
        if (!living(entity)) entity = nullptr; // ServerMessageGunKill: killedEntity is a LivingEntity or null
        post<ev::EntityKillByGunEvent>(bullet, entity, attacker, std::move(gunId), std::move(displayId), packet.amount,
            packet.headshot, packet.headshotMultiplier, LogicalSide::CLIENT);
    } else {
        post<ev::EntityHurtByGunEvent::Post>(bullet, entity, attacker, std::move(gunId), std::move(displayId),
            packet.amount, packet.headshot, packet.headshotMultiplier, LogicalSide::CLIENT);
    }
}

class GunEventHandler final : public ll::network::PacketHandlerBase<GunEventHandler, net::GunEventPacket> {
public:
    void handlePacket(NetworkIdentifier const&, NetEventCallback&, ll::network::PacketSide, net::GunEventPacket const& packet) const {
        if (!packet.valid) return;
        auto copy = std::make_shared<net::GunEventPacket>(packet);
        auto world = shooter::worldToken();
        ll::thread::ClientThreadExecutor::getDefault().execute([copy, world] {
            ClientItemRegistryScope itemRegistryScope;
            if (world && world == shooter::worldToken()) dispatch(*copy);
        });
    }
};

class GunHitEventHandler final : public ll::network::PacketHandlerBase<GunHitEventHandler, net::GunHitEventPacket> {
public:
    void handlePacket(NetworkIdentifier const&, NetEventCallback&, ll::network::PacketSide, net::GunHitEventPacket const& packet) const {
        if (!packet.valid) return;
        auto copy = std::make_shared<net::GunHitEventPacket>(packet);
        auto world = shooter::worldToken();
        ll::thread::ClientThreadExecutor::getDefault().execute([copy, world] {
            ClientItemRegistryScope itemRegistryScope;
            if (world && world == shooter::worldToken()) dispatchHit(*copy);
        });
    }
};

} // namespace
} // namespace tacz::client::gunevents
