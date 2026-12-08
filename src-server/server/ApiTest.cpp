#include "server/ApiTest.h"

#include <array>
#include <cmath>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "ll/api/command/CommandHandle.h"
#include "ll/api/event/EventBus.h"
#include "ll/api/event/ListenerBase.h"
#include "ll/api/io/Logger.h"
#include "ll/api/service/Bedrock.h"

#include "mc/deps/nbt/CompoundTag.h"
#include "mc/deps/nbt/CompoundTagVariant.h"
#include "mc/deps/nbt/IntTag.h"
#include "mc/deps/nbt/StringTag.h"
#include "mc/legacy/ActorUniqueID.h"
#include "mc/server/commands/CommandOrigin.h"
#include "mc/server/commands/CommandOutput.h"
#include "mc/server/commands/CommandRawText.h"
#include "mc/world/actor/Actor.h"
#include "mc/world/actor/player/Player.h"
#include "mc/world/item/ItemStack.h"
#include "mc/world/level/Level.h"

#include "debug/RenderDebug.h"
#include "mod/TaczMod.h"
#include "server/ApiTestPacks.h"
#include "server/ApiTestShooter.h"
#include "server/CreativeCatalog.h"
#include "nbt/AmmoBoxItem.h"
#include "nbt/GunItem.h"
#include "pack/GunPackLoader.h"
#include "tacz/api/DefaultAssets.h"
#include "tacz/api/TimelessAPI.h"
#include "tacz/api/entity/IGunOperator.h"
#include "tacz/api/entity/ReloadState.h"
#include "tacz/api/event/client/SwapItemWithOffHand.h"
#include "tacz/api/event/common/AttachmentPropertyEvent.h"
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
#include "tacz/api/event/server/AmmoHitBlockEvent.h"
#include "tacz/api/item/FireMode.h"
#include "tacz/api/item/IAmmo.h"
#include "tacz/api/item/IAmmoBox.h"
#include "tacz/api/item/IAttachment.h"
#include "tacz/api/item/IBlock.h"
#include "tacz/api/item/IGun.h"
#include "tacz/api/item/attachment/AttachmentType.h"
#include "tacz/api/item/builder/AmmoBoxItemBuilder.h"
#include "tacz/api/item/builder/AmmoItemBuilder.h"
#include "tacz/api/item/builder/AttachmentItemBuilder.h"
#include "tacz/api/item/builder/BlockItemBuilder.h"
#include "tacz/api/item/builder/GunItemBuilder.h"
#include "tacz/api/item/nbt/AmmoBoxItemDataAccessor.h"
#include "tacz/api/item/nbt/AttachmentItemDataAccessor.h"
#include "tacz/api/item/nbt/GunItemDataAccessor.h"
#include "tacz/api/modifier/AttachmentPropertyManager.h"

namespace tacz::server::apitest {
namespace {

namespace ev = api::event::common;
using api::LogicalSide;
using api::entity::IGunOperator;
using api::item::IGun;

ll::io::Logger& logger() { return TaczMod::getInstance().getSelf().getLogger(); }

struct SideState {
    bool        monitor = false;
    Sink        sink;
    std::string cancel;
};
std::mutex                          stateMutex;
std::array<SideState, 2>            sides;
std::mutex                          listenerMutex;
std::vector<ll::event::ListenerPtr> listeners;

constexpr std::array<std::string_view, 7> CancelKinds{"shoot", "fire", "reload", "fireselect", "melee", "hurtpre", "ammohitblock"};

size_t indexOf(LogicalSide side) { return side == LogicalSide::CLIENT ? 0 : 1; }
char const* sideName(LogicalSide side) { return side == LogicalSide::CLIENT ? "CLIENT" : "SERVER"; }

std::string actorName(Actor const* actor) {
    if (!actor) return "null";
    if (actor->isPlayer()) return static_cast<Player const*>(actor)->getRealName();
    return actor->getTypeName();
}
std::string gunName(ItemStackBase const& stack) {
    auto id = IGun::getGunId(stack);
    return id ? id->toString() : std::string("-");
}

bool shouldCancel(LogicalSide side, std::string_view kind) {
    std::lock_guard lock(stateMutex);
    return sides[indexOf(side)].cancel == kind;
}

void emit(LogicalSide side, std::string const& text) {
    Sink sink;
    {
        std::lock_guard lock(stateMutex);
        auto const& state = sides[indexOf(side)];
        if (!state.monitor) return;
        sink = state.sink;
    }
    auto line = fmt::format("[apitest][{}] {}", sideName(side), text);
    logger().info("{}", line);
    if (sink) sink(line);
}

template <class E>
void cancellable(E& event, LogicalSide side, std::string_view kind, std::string const& text) {
    if (shouldCancel(side, kind)) event.cancel();
    emit(side, fmt::format("{} cancelled={}", text, event.isCancelled()));
}

// A SERVER listener calling back into IGunOperator must not deadlock (shooter locks are released or recursive).
std::string operatorProbe(Actor& shooter, LogicalSide side) {
    if (side != LogicalSide::SERVER) return {};
    auto op    = IGunOperator::fromLivingEntity(shooter);
    auto cache = op.getCacheProperty();
    return fmt::format(" | reentrant shootCD={} reload={} cacheRpm={}", op.getSynShootCoolDown(),
        static_cast<int>(op.getSynReloadState().getStateType()), cache ? std::to_string(cache->rpm) : std::string("none"));
}

void ensureListeners() {
    std::lock_guard lock(listenerMutex);
    if (!listeners.empty()) return;
    auto& bus = ll::event::EventBus::getInstance();
    auto  pri = ll::event::EventPriority::Low;
    listeners.push_back(bus.emplaceListener<ev::GunShootEvent>([](ev::GunShootEvent& e) {
        auto side = e.getLogicalSide();
        cancellable(e, side, "shoot", fmt::format("GunShootEvent shooter={} gun={}{}", actorName(&e.getShooter()),
            gunName(e.getGunItemStack()), operatorProbe(e.getShooter(), side)));
    }, pri));
    listeners.push_back(bus.emplaceListener<ev::GunFireEvent>([](ev::GunFireEvent& e) {
        cancellable(e, e.getLogicalSide(), "fire",
            fmt::format("GunFireEvent shooter={} gun={}", actorName(&e.getShooter()), gunName(e.getGunItemStack())));
    }, pri));
    listeners.push_back(bus.emplaceListener<ev::GunFirePostEvent>([](ev::GunFirePostEvent& e) {
        emit(e.getLogicalSide(),
            fmt::format("GunFirePostEvent shooter={} gun={}", actorName(&e.getShooter()), gunName(e.getGunItemStack())));
    }, pri));
    listeners.push_back(bus.emplaceListener<ev::GunReloadEvent>([](ev::GunReloadEvent& e) {
        auto side = e.getLogicalSide();
        cancellable(e, side, "reload", fmt::format("GunReloadEvent entity={} gun={}{}", actorName(&e.getEntity()),
            gunName(e.getGunItemStack()), operatorProbe(e.getEntity(), side)));
    }, pri));
    listeners.push_back(bus.emplaceListener<ev::GunFinishReloadEvent>([](ev::GunFinishReloadEvent& e) {
        emit(e.getLogicalSide(),
            fmt::format("GunFinishReloadEvent entity={} gun={}", actorName(&e.getEntity()), gunName(e.getGunItemStack())));
    }, pri));
    listeners.push_back(bus.emplaceListener<ev::GunFireSelectEvent>([](ev::GunFireSelectEvent& e) {
        cancellable(e, e.getLogicalSide(), "fireselect",
            fmt::format("GunFireSelectEvent shooter={} gun={}", actorName(&e.getShooter()), gunName(e.getGunItemStack())));
    }, pri));
    listeners.push_back(bus.emplaceListener<ev::GunDrawEvent>([](ev::GunDrawEvent& e) {
        emit(e.getLogicalSide(), fmt::format("GunDrawEvent entity={} previous={} current={}", actorName(&e.getEntity()),
            gunName(e.getPreviousGunItem()), gunName(e.getCurrentGunItem())));
    }, pri));
    listeners.push_back(bus.emplaceListener<ev::GunMeleeEvent>([](ev::GunMeleeEvent& e) {
        cancellable(e, e.getLogicalSide(), "melee",
            fmt::format("GunMeleeEvent shooter={} gun={}", actorName(&e.getShooter()), gunName(e.getGunItemStack())));
    }, pri));
    listeners.push_back(bus.emplaceListener<ev::EntityHurtByGunEvent::Pre>([](ev::EntityHurtByGunEvent::Pre& e) {
        cancellable(e, e.getLogicalSide(), "hurtpre",
            fmt::format("EntityHurtByGunEvent.Pre target={} attacker={} gun={} base={:.2f} headshot={} x{:.2f} amount={:.2f}",
                actorName(e.getHurtEntity()), actorName(e.getAttacker()), e.getGunId().toString(), e.getBaseAmount(),
                e.isHeadShot(), e.getHeadshotMultiplier(), e.getAmount()));
    }, pri));
    listeners.push_back(bus.emplaceListener<ev::EntityHurtByGunEvent::Post>([](ev::EntityHurtByGunEvent::Post& e) {
        emit(e.getLogicalSide(),
            fmt::format("EntityHurtByGunEvent.Post target={} attacker={} gun={} display={} base={:.2f} headshot={} x{:.2f}",
                actorName(e.getHurtEntity()), actorName(e.getAttacker()), e.getGunId().toString(),
                e.getGunDisplayId().toString(), e.getBaseAmount(), e.isHeadShot(), e.getHeadshotMultiplier()));
    }, pri));
    listeners.push_back(bus.emplaceListener<ev::EntityKillByGunEvent>([](ev::EntityKillByGunEvent& e) {
        emit(e.getLogicalSide(),
            fmt::format("EntityKillByGunEvent killed={} attacker={} gun={} damage={:.2f} headshot={} x{:.2f}",
                actorName(e.getKilledEntity()), actorName(e.getAttacker()), e.getGunId().toString(), e.getBaseDamage(),
                e.isHeadShot(), e.getHeadshotMultiplier()));
    }, pri));
    listeners.push_back(bus.emplaceListener<api::event::server::AmmoHitBlockEvent>([](api::event::server::AmmoHitBlockEvent& e) {
        cancellable(e, LogicalSide::SERVER, "ammohitblock",
            fmt::format("AmmoHitBlockEvent gun={} ammo={} block=({},{},{}) face={}", e.getGunId().toString(),
                e.getAmmoId().toString(), e.getBlockX(), e.getBlockY(), e.getBlockZ(), static_cast<int>(e.getHitFace())));
    }, pri));
    listeners.push_back(bus.emplaceListener<api::event::client::SwapItemWithOffHand>([](api::event::client::SwapItemWithOffHand&) {
        emit(LogicalSide::CLIENT, "SwapItemWithOffHand");
    }, pri));
}

Player* originPlayer(CommandOrigin const& origin) {
    auto* entity = origin.getEntity();
    return entity && entity->isPlayer() ? static_cast<Player*>(entity) : nullptr;
}

bool gate(CommandOutput& output) {
    if (debug::debugMode.load(std::memory_order_acquire)) return true;
    output.error("[apitest] off by default: enable it with /tacz debug true");
    return false;
}

void deliver(CommandOrigin const& origin, CommandOutput& output, Report const& report, std::string_view what) {
    auto* player = originPlayer(origin);
    for (auto const& line : report.lines) {
        logger().info("[apitest] {}", stripColors(line));
        if (player) player->sendMessage(line);
        else output.success(stripColors(line));
    }
    auto summary = report.summary(what);
    logger().info("{}", summary);
    if (report.fail) output.error(summary);
    else output.success(summary);
}

bool near(float a, float b) { return std::abs(a - b) < 1e-4f; }

void scopeNbtChecks(Report& r) {
    using namespace api::item;
    using namespace api::item::builder;

    ItemStack gun;
    for (auto const& [gunId, index] : api::TimelessAPI::getAllCommonGunIndex()) {
        auto candidate = GunItemBuilder::create().setId(gunId).forceBuild();
        if (!candidate.isNull() && IGun::allowAttachmentType(candidate, AttachmentType::SCOPE)) {
            gun = std::move(candidate);
            break;
        }
    }
    if (gun.isNull() || !gun.mUserData) {
        r.check("scope NBT fixture", false, "actual=no scope-capable gun expected=scope-capable gun");
        return;
    }

    auto packs = TaczMod::getInstance().gunPacksSnapshot();
    if (packs) {
        for (auto const& [id, entry] : packs->attachments()) {
            if (attachmentTypeFromName(entry.index.type) != AttachmentType::SCOPE || !entry.index.display) continue;
            auto const* display = packs->attachmentDisplay(*entry.index.display);
            if (!display || !display->zoom || display->zoom->size() != 2) continue;
            auto const& zooms = *display->zoom;
            if (near(zooms.front(), zooms.back())) continue;

            api::ResourceLocation const scopeId{id.ns, id.path};
            CompoundTag scopeTag;
            scopeTag["AttachmentId"] = StringTag{id.toString()};
            CompoundTag saved;
            saved["tag"] = std::move(scopeTag);
            (*gun.mUserData)["AttachmentSCOPE"] = std::move(saved);
            auto const actualId = IGun::getAttachmentId(gun, AttachmentType::SCOPE);
            r.check("IGun.getAttachmentId from tag only", actualId == scopeId,
                fmt::format("actual={} expected={}", actualId ? actualId->toString() : "nullopt", id.toString()));
            auto const rebuilt = IGun::getAttachment(gun, AttachmentType::SCOPE);
            r.check("IGun.getAttachment from tag only", rebuilt.isNull(),
                fmt::format("actual={} expected=empty", rebuilt.isNull() ? "empty" : rebuilt.getTypeName()));
            auto const state = ::tacz::nbt::readGun(gun);
            auto const gameplayId = state ? state->attachments[0] : "no gun state";
            r.check("readGun ignores incomplete scope stack", state && gameplayId.empty(),
                fmt::format("actual={} expected=empty", gameplayId.empty() ? "empty" : gameplayId));

            auto scope = AttachmentItemBuilder::create().setId(scopeId).build();
            IAttachment::setZoomNumber(scope, -1);
            auto const actualNumber = IAttachment::getZoomNumber(scope);
            r.check("IAttachment.set/getZoomNumber", actualNumber == -1,
                fmt::format("actual={} expected=-1", actualNumber));
            if (scope.mUserData) {
                auto& stored = (*gun.mUserData)["AttachmentSCOPE"].get<CompoundTag>();
                stored["tag"] = *scope.mUserData;
            }
            auto const actualZoom = IGun::getAimingZoom(gun);
            r.check("IGun.getAimingZoom (ZoomNumber=-1)", actualNumber == -1 && near(actualZoom, zooms.front()),
                fmt::format("actual={} expected={} scope={}", actualZoom, zooms.front(), id.toString()));

            if (auto* stored = IGun::getAttachmentTag(gun, AttachmentType::SCOPE)) {
                api::item::nbt::AttachmentItemDataAccessor::setZoomNumberToTag(*stored, static_cast<int>(zooms.size() - 1));
            }
            auto const lastZoom = IGun::getAimingZoom(gun);
            r.check("IGun.getAimingZoom (last zoom tier)", near(lastZoom, zooms.back()),
                fmt::format("actual={} expected={} scope={}", lastZoom, zooms.back(), id.toString()));
            return;
        }
    }
    r.check("scope NBT fixture", false, "actual=no suitable scope expected=loaded scope with two distinct zoom tiers");
}

void itemChecks(Report& r) {
    using namespace api::item;
    using namespace api::item::builder;
    using api::DefaultAssets;
    using api::TimelessAPI;
    auto guns = TimelessAPI::getAllCommonGunIndex();
    r.check("TimelessAPI.getAllCommonGunIndex", !guns.empty(), fmt::format("{} guns", guns.size()));
    if (!guns.empty()) {
        auto const& gid = guns.front().first;
        ItemStack   gun = GunItemBuilder::create().setId(gid).setAmmoCount(5).build();
        r.check("GunItemBuilder.build", !gun.isNull() && IGun::isGun(gun), gid.toString());
        if (!gun.isNull()) {
            r.check("IGun.getGunId", IGun::getGunId(gun) == gid);
            r.check("GunItemBuilder ammo count", IGun::getCurrentAmmoCount(gun) == 5,
                fmt::format("{}", IGun::getCurrentAmmoCount(gun)));
            IGun::setCurrentAmmoCount(gun, 3);
            r.check("IGun.set/getCurrentAmmoCount", IGun::getCurrentAmmoCount(gun) == 3);
            if (!IGun::useInventoryAmmo(gun)) {
                IGun::reduceCurrentAmmoCount(gun);
                r.check("IGun.reduceCurrentAmmoCount", IGun::getCurrentAmmoCount(gun) == 2);
            } else {
                r.info("IGun.reduceCurrentAmmoCount skipped: inventory-fed gun");
            }
            IGun::setBulletInBarrel(gun, true);
            r.check("IGun.set/hasBulletInBarrel", IGun::hasBulletInBarrel(gun));
            IGun::setDummyAmmoAmount(gun, 7);
            IGun::setMaxDummyAmmoAmount(gun, 9);
            r.check("IGun dummy ammo (DummyAmmo/MaxDummyAmmo)",
                IGun::getDummyAmmoAmount(gun) == 7 && IGun::getMaxDummyAmmoAmount(gun) == 9);
            IGun::setAttachmentLock(gun, true);
            r.check("IGun.set/hasAttachmentLock", IGun::hasAttachmentLock(gun));
            IGun::setHeatAmount(gun, 0.5f);
            r.check("IGun.setHeatAmount -> hasHeatData", IGun::hasHeatData(gun) && near(IGun::getHeatAmount(gun), 0.5f));
            IGun::setOverheatLocked(gun, true);
            r.check("IGun.set/isOverheatLocked", IGun::isOverheatLocked(gun));
            r.info(fmt::format("getRPM={} fireMode={} display={} maxAmmo={} canCrawl={} scopeAllowed={}", IGun::getRPM(gun),
                fireModeToName(IGun::getFireMode(gun)), IGun::getGunDisplayId(gun).toString(), IGun::getMaxAmmoCount(gun),
                IGun::isCanCrawl(gun), IGun::allowAttachmentType(gun, AttachmentType::SCOPE)));
            r.check("IGun.getLaserColor default red", !IGun::hasCustomLaserColor(gun) && IGun::getLaserColor(gun) == 0xFF0000);
            IGun::setLaserColor(gun, 0x00FF00);
            r.check("IGun.set/getLaserColor", IGun::hasCustomLaserColor(gun) && IGun::getLaserColor(gun) == 0x00FF00);
            r.check("IGun level curve is all zero (Java 1.2.0)", IGun::getMaxLevel() == 0 && IGun::getLevel(gun) == 0
                && IGun::getExp(gun) == 0 && IGun::getExpToNextLevel(gun) == 0 && IGun::getExpCurrentLevel(gun) == 0);
            IGun::setDummyAmmoAmount(gun, 7);
            IGun::setMaxDummyAmmoAmount(gun, 9);
            IGun::addDummyAmmoAmount(gun, 5);
            r.check("IGun.addDummyAmmoAmount caps at MaxDummyAmmo", IGun::hasMaxDummyAmmo(gun) && IGun::getDummyAmmoAmount(gun) == 9,
                fmt::format("{}", IGun::getDummyAmmoAmount(gun)));
            r.info(fmt::format("getAimingZoom={:.3f} lerpRPM={:.3f} lerpInaccuracy={:.3f}", IGun::getAimingZoom(gun),
                IGun::lerpRPM(gun), IGun::lerpInaccuracy(gun)));
            bool tested = false;
            for (auto const& [attId, attIndex] : TimelessAPI::getAllCommonAttachmentIndex()) {
                ItemStack att = AttachmentItemBuilder::create().setId(attId).build();
                if (att.isNull() || !IGun::allowAttachment(gun, att)) continue;
                auto const type = IAttachment::getType(att);
                IGun::installAttachment(gun, att);
                ItemStack back = IGun::getAttachment(gun, type);
                r.check("IGun.installAttachment -> getAttachment/getAttachmentId",
                    !back.isNull() && IAttachment::getAttachmentId(back) == attId && IGun::getAttachmentId(gun, type) == attId,
                    fmt::format("{} {}", attachmentTypeToName(type), attId.toString()));
                r.check("IGun.getAttachmentTag", api::item::nbt::AttachmentItemDataAccessor::getAttachmentIdFromTag(
                    IGun::getAttachmentTag(gun, type)) == attId);
                IGun::unloadAttachment(gun, type);
                r.check("IGun.unloadAttachment", IGun::getAttachment(gun, type).isNull() && !IGun::getAttachmentId(gun, type)
                    && !IGun::getAttachmentTag(gun, type));
                tested = true;
                break;
            }
            r.check("IGun.allowAttachment matched an attachment for install/unload", tested);
        }
    }
    r.check("GunItemBuilder.build unknown id -> empty",
        GunItemBuilder::create().setId({"apitest", "nope"}).build().isNull());
    auto modeGun = GunItemBuilder::create().setId({"apitest", "nope"}).forceBuild();
    r.check("GunItemBuilder.forceBuild unknown id", !modeGun.isNull());
    if (modeGun.mUserData) {
        auto const key = api::item::nbt::GunItemDataAccessor::GUN_FIRE_MODE_TAG;
        auto readWrittenMode = [&] {
            auto const& tag = *modeGun.mUserData;
            return tag.contains(key, Tag::String) ? static_cast<std::string const&>(tag[key]) : std::string("missing string");
        };
        auto const unknown = readWrittenMode();
        r.check("GunItemBuilder.forceBuild writes UNKNOWN", unknown == "UNKNOWN",
            fmt::format("actual={} expected=UNKNOWN", unknown));
        for (std::string_view name : {"auto", "AuTo"}) {
            (*modeGun.mUserData)[key] = StringTag{name};
            auto const actual = IGun::getFireMode(modeGun);
            auto const state = ::tacz::nbt::readGun(modeGun);
            r.check("GunFireMode NBT casing", actual == FireMode::AUTO && state && state->fireMode == pack::FireMode::Auto,
                fmt::format("nbt={} API actual={} gameplay actual={} expected=AUTO", name, fireModeToName(actual),
                    state ? ::tacz::nbt::fireModeName(state->fireMode) : "no gun state"));
        }
        IGun::setFireMode(modeGun, FireMode::AUTO);
        auto const written = readWrittenMode();
        r.check("IGun.setFireMode NBT casing", written == "AUTO", fmt::format("actual={} expected=AUTO", written));
    } else {
        r.check("GunFireMode NBT fixture", false, "actual=no gun NBT expected=gun NBT");
    }
    auto const autoMode = fireModeFromName("auto");
    auto const burstMode = fireModeFromName("Burst");
    r.check("fireModeFromName is case-insensitive", autoMode == FireMode::AUTO && burstMode == FireMode::BURST,
        fmt::format("actual={}/{} expected=AUTO/BURST", fireModeToName(autoMode), fireModeToName(burstMode)));

    using api::entity::ReloadState;
    using State = ReloadState::StateType;
    ReloadState const idle(State::NOT_RELOADING, 100);
    ReloadState const same(State::NOT_RELOADING, 100);
    ReloadState const otherCountDown(State::NOT_RELOADING, 200);
    ReloadState const otherStage(State::EMPTY_RELOAD_FEEDING, 100);
    r.check("ReloadState equality (same stage and raw countdown)", idle == same,
        fmt::format("actual={} expected=true", idle == same));
    r.check("ReloadState equality (different idle countdowns)", idle != otherCountDown && idle.getCountDown() == -1
            && otherCountDown.getCountDown() == -1,
        fmt::format("actual={} expected=false getter={}/{} expected=-1/-1", idle == otherCountDown,
            idle.getCountDown(), otherCountDown.getCountDown()));
    r.check("ReloadState equality (different stages)", idle != otherStage,
        fmt::format("actual={} expected=false", idle == otherStage));
    r.check("DefaultAssets default attachment", DefaultAssets::defaultAttachmentId() == api::ResourceLocation{"tacz", "sight_sro_dot"});

    auto levelBox = AmmoBoxItemBuilder::create().build();
    if (!levelBox.isNull() && levelBox.mUserData) {
        IAmmoBox::setAmmoLevel(levelBox, 3);
        auto const actual = IAmmoBox::getAmmoLevel(levelBox);
        r.check("IAmmoBox.set/getAmmoLevel(3)", actual == 3, fmt::format("actual={} expected=3", actual));
        auto const gameplay = ::tacz::nbt::readAmmoBox(levelBox);
        r.check("readAmmoBox gameplay tier", gameplay && gameplay->level == 2,
            fmt::format("actual={} expected=2", gameplay ? std::to_string(gameplay->level) : "no box state"));
        auto const key = api::item::nbt::AmmoBoxItemDataAccessor::LEVEL_TAG;
        (*levelBox.mUserData)[key] = IntTag{-1};
        auto const negative = IAmmoBox::getAmmoLevel(levelBox);
        r.check("IAmmoBox.getAmmoLevel with negative NBT", negative == -1,
            fmt::format("actual={} expected=-1", negative));
        levelBox.mUserData->erase(key);
        auto const missing = IAmmoBox::getAmmoLevel(levelBox);
        r.check("IAmmoBox.getAmmoLevel without Level", missing == 0, fmt::format("actual={} expected=0", missing));
    } else {
        r.check("ammo box NBT fixture", false, "actual=no ammo box NBT expected=ammo box NBT");
    }

    scopeNbtChecks(r);

    auto ammos = TimelessAPI::getAllCommonAmmoIndex();
    if (!ammos.empty()) {
        auto const& aid  = ammos.front().first;
        ItemStack   ammo = AmmoItemBuilder::create().setId(aid).setCount(3).build();
        r.check("AmmoItemBuilder.build", !ammo.isNull() && IAmmo::isAmmo(ammo) && IAmmo::getAmmoId(ammo) == aid, aid.toString());
        ItemStack box = AmmoBoxItemBuilder::create().setAmmoId(aid).setAmmoCount(10).setAmmoLevel(1).build();
        r.check("AmmoBoxItemBuilder.build", !box.isNull() && IAmmoBox::isAmmoBox(box) && IAmmoBox::getAmmoId(box) == aid
            && IAmmoBox::getAmmoCount(box) == 10 && IAmmoBox::getAmmoLevel(box) == 1 && !IAmmoBox::isCreative(box),
            fmt::format("count={} level={}", IAmmoBox::getAmmoCount(box), IAmmoBox::getAmmoLevel(box)));
        if (!box.isNull()) {
            IAmmoBox::setAmmoCount(box, 4);
            r.check("IAmmoBox.set/getAmmoCount", IAmmoBox::getAmmoCount(box) == 4);
        }
    } else {
        r.info("no ammo loaded: ammo checks skipped");
    }
    auto attachments = TimelessAPI::getAllCommonAttachmentIndex();
    if (!attachments.empty()) {
        auto const& id  = attachments.front().first;
        ItemStack   att = AttachmentItemBuilder::create().setId(id).build();
        r.check("AttachmentItemBuilder.build",
            !att.isNull() && IAttachment::isAttachment(att) && IAttachment::getAttachmentId(att) == id,
            fmt::format("{} type={}", id.toString(), attachmentTypeToName(IAttachment::getType(att))));
    }
    if (TimelessAPI::getCommonBlockIndex(DefaultAssets::defaultBlockId())) {
        ItemStack block = BlockItemBuilder::create().build();
        r.check("BlockItemBuilder default id", !block.isNull() && IBlock::isTaczBlock(block)
            && IBlock::getBlockId(block) == DefaultAssets::defaultBlockId());
    } else {
        r.info("tacz:gun_smith_table not loaded: block check skipped");
    }
}

void cacheChecks(Report& r, Player& player) {
    using api::GunProperties;
    using api::modifier::AttachmentCacheProperty;
    using api::modifier::AttachmentPropertyManager;
    ItemStack const& stack = player.getSelectedItem();
    if (!IGun::isGun(stack)) {
        r.check("holding a gun", false, "hold a gun for the cache checks");
        return;
    }
    auto const gunId = IGun::getGunId(stack);
    auto const idx   = gunId ? api::TimelessAPI::getCommonGunIndex(*gunId) : std::nullopt;
    r.check("CommonGunIndexView.getGunData", idx.has_value() && idx->getGunData().roundsPerMinute > 0,
        idx ? fmt::format("rpm={} weight={:.2f}", idx->getGunData().roundsPerMinute, idx->getGunData().weight) : "missing");

    auto const mods = AttachmentPropertyManager::getModifiers();
    r.check("AttachmentPropertyManager.getModifiers includes 17 built-ins", mods.size() >= 17 && mods[0].first == "ads"
        && mods[16].first == "movement_speed", fmt::format("count={}", mods.size()));

    int  posted   = 0;
    auto listener = ll::event::EventBus::getInstance().emplaceListener<ev::AttachmentPropertyEvent>(
        [&posted](ev::AttachmentPropertyEvent&) { ++posted; });
    r.check("AttachmentPropertyEvent listener added", listener != nullptr);

    if (idx) {
        AttachmentCacheProperty direct;
        direct.eval(stack, idx->getGunData());
        r.check("AttachmentCacheProperty.eval is side-effect free", posted == 0, fmt::format("posted={}", posted));
        r.check("AttachmentCacheProperty.getCache(GunProperties)",
            direct.getCache(GunProperties::ROUNDS_PER_MINUTE) == direct.rpm
                && direct.getCache(GunProperties::WEIGHT) == direct.weight
                && direct.getCache<int>("rpm") != nullptr && *direct.getCache<int>("rpm") == direct.rpm,
            fmt::format("rpm={} ads={:.3f} recoil=({:.2f},{:.2f}) move=({:.2f},{:.2f},{:.2f})",
                direct.rpm, direct.ads, direct.recoil.left().eval(), direct.recoil.right().eval(),
                direct.moveSpeed.baseMultiplier, direct.moveSpeed.aimMultiplier, direct.moveSpeed.reloadMultiplier));
    }

    AttachmentPropertyManager::postChangeEvent(player, stack);
    if (listener) ll::event::EventBus::getInstance().removeListener(listener);
    r.check("postChangeEvent posts AttachmentPropertyEvent once", posted == 1, fmt::format("{}", posted));
    auto op    = IGunOperator::fromLivingEntity(player);
    auto cache = op.getCacheProperty();
    r.check("IGunOperator.getCacheProperty", cache.has_value(),
        cache ? fmt::format("rpm={} ads={:.3f} weight={:.2f} pierce={} silence={}/{}", cache->rpm, cache->ads, cache->weight,
                    cache->pierce, cache->silence.first, cache->silence.second)
              : std::string{});
    if (cache) {
        auto edited = *cache;
        edited.weight += 1.f;
        op.updateCacheProperty(edited);
        auto back = op.getCacheProperty();
        r.check("IGunOperator.updateCacheProperty round trip", back && near(back->weight, edited.weight));
        AttachmentPropertyManager::postChangeEvent(player, stack);
        auto restored = op.getCacheProperty();
        r.check("postChangeEvent rebuilds the cache", restored && near(restored->weight, cache->weight),
            restored ? fmt::format("weight={:.2f}", restored->weight) : std::string("none"));
    }
}

void operatorInfo(Report& r, Player& player) {
    auto op = IGunOperator::fromLivingEntity(player);
    r.info(fmt::format("getSyn shootCD={} meleeCD={} drawCD={} bolting={} reload={}/{} aim={:.3f}/{} sprint={:.3f}",
        op.getSynShootCoolDown(), op.getSynMeleeCoolDown(), op.getSynDrawCoolDown(), op.getSynIsBolting(),
        static_cast<int>(op.getSynReloadState().getStateType()), op.getSynReloadState().getCountDown(),
        op.getSynAimingProgress(), op.getSynIsAiming(), op.getSynSprintTime()));
    r.info(fmt::format("needCheckAmmo={} consumesAmmoOrNot={} processedSprint(true)={}", op.needCheckAmmo(),
        op.consumesAmmoOrNot(), op.getProcessedSprintStatus(true)));
    r.check("IGunOperator.getCacheProperty while holding a gun", !IGun::isGun(player.getSelectedItem()) || op.getCacheProperty());
}

struct Action {
    char const* name;
    std::string (*run)(Player&);
};
constexpr Action ServerActions[] = {
    {"shoot", [](Player& p) {
         auto rot = p.getRotation();
         return std::string(shootResultName(IGunOperator::fromLivingEntity(p).shoot(rot.x, rot.y)));
     }},
    {"draw", [](Player& p) { IGunOperator::fromLivingEntity(p).draw(); return std::string("called"); }},
    {"reload", [](Player& p) { IGunOperator::fromLivingEntity(p).reload(); return std::string("called"); }},
    {"cancelreload", [](Player& p) { IGunOperator::fromLivingEntity(p).cancelReload(); return std::string("called"); }},
    {"unload", [](Player& p) { IGunOperator::fromLivingEntity(p).unloadAmmo(); return std::string("called"); }},
    {"bolt", [](Player& p) { IGunOperator::fromLivingEntity(p).bolt(); return std::string("called"); }},
    {"fireselect", [](Player& p) { IGunOperator::fromLivingEntity(p).fireSelect(); return std::string("called"); }},
    {"zoom", [](Player& p) { IGunOperator::fromLivingEntity(p).zoom(); return std::string("called"); }},
    {"melee", [](Player& p) { IGunOperator::fromLivingEntity(p).melee(); return std::string("called"); }},
    {"aimon", [](Player& p) { IGunOperator::fromLivingEntity(p).aim(true); return std::string("called"); }},
    {"aimoff", [](Player& p) { IGunOperator::fromLivingEntity(p).aim(false); return std::string("called"); }},
    {"crawlon", [](Player& p) { IGunOperator::fromLivingEntity(p).crawl(true); return std::string("called"); }},
    {"crawloff", [](Player& p) { IGunOperator::fromLivingEntity(p).crawl(false); return std::string("called"); }},
    {"initialdata", [](Player& p) { IGunOperator::fromLivingEntity(p).initialData(); return std::string("called"); }},
};

Sink playerSink(Player& player) {
    auto uid = player.getOrCreateUniqueID();
    return [uid](std::string const& line) {
        auto level = ll::service::getLevel();
        auto* actor = level ? level->fetchEntity(uid, false) : nullptr;
        if (actor && actor->isPlayer()) static_cast<Player*>(actor)->sendMessage(line);
    };
}

} // namespace

std::string_view shootResultName(api::entity::ShootResult result) {
    using R = api::entity::ShootResult;
    switch (result) {
    case R::SUCCESS: return "SUCCESS";
    case R::UNKNOWN_FAIL: return "UNKNOWN_FAIL";
    case R::COOL_DOWN: return "COOL_DOWN";
    case R::NO_AMMO: return "NO_AMMO";
    case R::NOT_DRAW: return "NOT_DRAW";
    case R::NOT_GUN: return "NOT_GUN";
    case R::ID_NOT_EXIST: return "ID_NOT_EXIST";
    case R::NEED_BOLT: return "NEED_BOLT";
    case R::IS_RELOADING: return "IS_RELOADING";
    case R::IS_DRAWING: return "IS_DRAWING";
    case R::IS_BOLTING: return "IS_BOLTING";
    case R::IS_MELEE: return "IS_MELEE";
    case R::IS_SPRINTING: return "IS_SPRINTING";
    case R::NETWORK_FAIL: return "NETWORK_FAIL";
    case R::FORGE_EVENT_CANCEL: return "FORGE_EVENT_CANCEL";
    case R::OVERHEATED: return "OVERHEATED";
    }
    return "?";
}

void setMonitor(LogicalSide side, bool enabled, Sink sink) {
    if (enabled) ensureListeners();
    std::lock_guard lock(stateMutex);
    auto& state   = sides[indexOf(side)];
    state.monitor = enabled;
    state.sink    = enabled ? std::move(sink) : Sink{};
}

bool setCancel(LogicalSide side, std::string_view kind) {
    if (kind != "none" && std::ranges::find(CancelKinds, kind) == CancelKinds.end()) return false;
    if (kind != "none") ensureListeners();
    std::lock_guard lock(stateMutex);
    sides[indexOf(side)].cancel = kind == "none" ? std::string{} : std::string(kind);
    return true;
}

std::string_view cancelKinds() { return "shoot|fire|reload|fireselect|melee|hurtpre|ammohitblock|none"; }

void shutdown() {
    {
        std::lock_guard lock(stateMutex);
        sides = {};
    }
    std::lock_guard lock(listenerMutex);
    for (auto& listener : listeners)
        if (listener) ll::event::EventBus::getInstance().removeListener(listener);
    listeners.clear();
}

struct PackPathParams { CommandRawText path; };

void registerServerCommand(ll::command::CommandHandle& command) {
    command.overload().text("apitest").text("packs").execute([](CommandOrigin const& origin, CommandOutput& output) {
        if (!gate(output)) return;
        Report r;
        packChecks(r, originPlayer(origin));
        deliver(origin, output, r, "packs");
    });
    command.overload().text("apitest").text("creative").execute([](CommandOrigin const&, CommandOutput& output) {
        if (!gate(output)) return;
        auto level = ll::service::getLevel();
        if (!level) return output.error("[apitest] no level");
        auto line = creative::describeServerCreativeRegistry(*level);
        logger().info("{}", line);
        output.success(line);
    });
    command.overload<PackPathParams>().text("apitest").text("packs").text("register").required("path")
        .execute([](CommandOrigin const& origin, CommandOutput& output, PackPathParams const& params) {
            if (!gate(output)) return;
            std::string text = params.path.mText;
            if (text.size() >= 2 && text.front() == '"' && text.back() == '"') text = text.substr(1, text.size() - 2);
            if (text.empty()) return output.error("Usage: /tacz apitest packs register <path>");
            Report r;
            registerExtraForTest(r, std::filesystem::path(std::u8string(text.begin(), text.end())));
            deliver(origin, output, r, "packs register");
        });
    command.overload().text("apitest").text("shoot").execute([](CommandOrigin const& origin, CommandOutput& output) {
        if (!gate(output)) return;
        auto* player = originPlayer(origin);
        if (!player) return output.error("[apitest] player only");
        Report r;
        shootChecks(r, *player);
        deliver(origin, output, r, "shoot");
    });
    command.overload().text("apitest").text("reloaderror").execute([](CommandOrigin const& origin, CommandOutput& output) {
        if (!gate(output)) return;
        auto* player = originPlayer(origin);
        if (!player) return output.error("[apitest] player only");
        Report r;
        reloadErrorChecks(r, *player);
        deliver(origin, output, r, "reloaderror");
    });
    command.overload().text("apitest").text("items").execute([](CommandOrigin const& origin, CommandOutput& output) {
        if (!gate(output)) return;
        Report r;
        itemChecks(r);
        deliver(origin, output, r, "items");
    });
    command.overload().text("apitest").text("cache").execute([](CommandOrigin const& origin, CommandOutput& output) {
        if (!gate(output)) return;
        auto* player = originPlayer(origin);
        if (!player) return output.error("[apitest] player only");
        Report r;
        cacheChecks(r, *player);
        deliver(origin, output, r, "cache");
    });
    command.overload().text("apitest").text("operator").execute([](CommandOrigin const& origin, CommandOutput& output) {
        if (!gate(output)) return;
        auto* player = originPlayer(origin);
        if (!player) return output.error("[apitest] player only");
        Report r;
        operatorInfo(r, *player);
        deliver(origin, output, r, "operator");
    });
    command.overload().text("apitest").text("all").execute([](CommandOrigin const& origin, CommandOutput& output) {
        if (!gate(output)) return;
        Report r;
        itemChecks(r);
        if (auto* player = originPlayer(origin)) {
            cacheChecks(r, *player);
            operatorInfo(r, *player);
        }
        deliver(origin, output, r, "all");
    });
    for (auto const& action : ServerActions) {
        command.overload().text("apitest").text("op").text(action.name)
            .execute([&action](CommandOrigin const& origin, CommandOutput& output) {
                if (!gate(output)) return;
                auto* player = originPlayer(origin);
                if (!player) return output.error("[apitest] player only");
                auto line = fmt::format("[apitest] IGunOperator.{} -> {}", action.name, action.run(*player));
                logger().info("{}", line);
                output.success(line);
            });
    }
    for (bool on : {true, false}) {
        command.overload().text("apitest").text("events").text(on ? "on" : "off")
            .execute([on](CommandOrigin const& origin, CommandOutput& output) {
                if (!gate(output)) return;
                auto* player = originPlayer(origin);
                setMonitor(LogicalSide::SERVER, on, player ? playerSink(*player) : Sink{});
                output.success(fmt::format("[apitest] SERVER event monitor {}", on ? "on" : "off"));
            });
    }
    for (auto kind : {"shoot", "fire", "reload", "fireselect", "melee", "hurtpre", "ammohitblock", "none"}) {
        command.overload().text("apitest").text("cancel").text(kind)
            .execute([kind](CommandOrigin const&, CommandOutput& output) {
                if (!gate(output)) return;
                setCancel(LogicalSide::SERVER, kind);
                output.success(fmt::format("[apitest] SERVER cancel = {}", kind));
            });
    }
}

} // namespace tacz::server::apitest
