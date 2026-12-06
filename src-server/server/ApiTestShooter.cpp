#include "server/ApiTestShooter.h"

#include "ll/api/event/EventBus.h"
#include "mc/deps/core/math/Vec2.h"
#include "mc/world/actor/player/Player.h"
#include "mc/world/item/ItemStack.h"

#include "mod/TaczMod.h"
#include "nbt/GunItem.h"
#include "server/ApiTest.h"
#include "server/Shooter.h"
#include "tacz/api/entity/IGunOperator.h"
#include "tacz/api/event/common/GunFinishReloadEvent.h"

namespace tacz::server::apitest {
namespace {

std::string describeCharge(gun::ChargeState const& charge) {
    return fmt::format("progress={}, firedProgress={}, charging={}, held={}, succeeded={}, ready={}, sequence={}",
        charge.progress, charge.firedProgress, charge.charging, charge.held, charge.succeeded, charge.ready,
        charge.readySequence);
}

} // namespace

void shootChecks(Report& r, Player& player) {
    auto item = nbt::readGun(player.getSelectedItem());
    auto packs = TaczMod::getInstance().gunPacksSnapshot();
    auto entry = item ? packs->gun(item->gunId) : nullptr;
    if (!entry || !entry->data.chargeDataFor(item->fireMode)) {
        r.check("IGunOperator.shoot charge gun", false, "expected a drawn gun in a charge fire mode");
        return;
    }
    auto before = shooter::chargeStateForApiTest(player);
    if (!before) {
        r.check("server charge state", false, "expected shooter state after the gun is drawn");
        return;
    }
    auto const& rot = player.getRotation();
    auto result = api::entity::IGunOperator::fromLivingEntity(player).shoot(rot.x, rot.y);
    auto after = shooter::chargeStateForApiTest(player);
    r.check("IGunOperator.shoot charge gun", result == api::entity::ShootResult::SUCCESS,
        fmt::format("expected=SUCCESS, actual={}", shootResultName(result)));
    r.check("IGunOperator.shoot preserves charge state", before == after,
        fmt::format("expected [{}], actual [{}]", describeCharge(*before), after ? describeCharge(*after) : "missing"));
}

void reloadErrorChecks(Report& r, Player& player) {
    using Event = api::event::common::GunFinishReloadEvent;
    auto& bus = ll::event::EventBus::getInstance();
    unsigned finishEvents = 0;
    struct ScopedListener {
        ll::event::EventBus& bus;
        ll::event::ListenerPtr listener;
        ~ScopedListener() { if (listener) bus.removeListener<Event>(listener); }
    } watch{bus, bus.emplaceListener<Event>([&](Event& e) {
        if (e.getLogicalSide() == api::LogicalSide::SERVER && &e.getEntity() == &player) ++finishEvents;
    })};
    if (!watch.listener) {
        r.check("GunFinishReloadEvent listener", false, "could not register test listener");
        return;
    }
    api::entity::IGunOperator::fromLivingEntity(player).reload();
    bool stopped = shooter::failReloadTickForApiTest(player);
    r.check("tick_reload error ends reload", stopped,
        fmt::format("expected stopped=true, actual={}; hold a drawn gun that can reload", stopped));
    r.check("tick_reload error suppresses GunFinishReloadEvent", stopped && finishEvents == 0,
        fmt::format("expected 0, actual {}", finishEvents));
}

} // namespace tacz::server::apitest
