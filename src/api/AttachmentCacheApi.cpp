#include "api/AttachmentCacheInternal.h"

#include <mutex>
#include <string>
#include <unordered_map>

#include "ll/api/event/EventBus.h"

#include "mc/world/actor/Actor.h"
#include "mc/world/item/ItemStackBase.h"

#include "tacz/api/event/common/AttachmentPropertyEvent.h"
#include "tacz/api/modifier/AttachmentPropertyManager.h"

#include "config/RuntimeConfig.h"
#include "mod/TaczMod.h"
#include "pack/AttachmentCache.h"

#ifdef TACZ_CLIENT
#include "ll/api/service/TargetedBedrock.h"
#include "mc/client/game/ClientInstance.h"
#include "mc/client/player/LocalPlayer.h"
#include "client/gameplay/ClientShooter.h"
#endif

namespace tacz::api::modifier::internal {
namespace {

struct SideState {
    std::unordered_map<int64_t, AttachmentCacheProperty> caches; // by ActorUniqueID
    ScriptHook                                           hook;
};

std::recursive_mutex gMutex;
SideState            gSides[2];

SideState& sideState(LogicalSide side) { return gSides[side == LogicalSide::CLIENT ? 0 : 1]; }

pack::CacheConfig cacheConfig(LogicalSide side) {
    auto const cfg = side == LogicalSide::CLIENT ? config::activeServerConfig() : config::serverConfig();
    pack::CacheConfig out;
    out.damage = {static_cast<float>(cfg.damageBaseMultiplier), static_cast<float>(cfg.headShotBaseMultiplier),
        static_cast<float>(cfg.armorIgnoreBaseMultiplier)};
    out.defaultFireSoundDistance = cfg.defaultGunFireSoundDistance;
    return out;
}

// AttachmentCacheProperty.eval for modifiers registered through the public API: each installed attachment's
// data that names the id (or one of its optional fields) is handed to readJson, then eval.
void evalCustom(AttachmentCacheProperty& cache, pack::GunPackRegistry const& packs, pack::GunData const& data,
    gun::InstalledAttachments const& installed, ItemStackBase const& gun) {
    for (auto const& modifier : AttachmentPropertyManager::getAllModifiers()) {
        if (!modifier) continue;
        auto id = modifier->getId();
        std::any value = modifier->initCacheErased(gun);
        std::vector<std::string> jsons;
        auto optional = modifier->getOptionalFields();
        for (size_t i = 0; i < installed.size(); ++i) {
            if (installed[i].empty()) continue;
            auto const* raw = pack::attachmentEffectData(packs, data, installed, i);
            if (!raw || !raw->is_object()) continue;
            bool has = raw->contains(id);
            for (auto const& field : optional) has = has || raw->contains(field);
            if (has) jsons.push_back(raw->dump());
        }
        if (!jsons.empty()) modifier->evalErased(jsons, value);
        cache.custom[id] = std::move(value);
    }
}

} // namespace

void setScriptHook(LogicalSide side, ScriptHook hook) {
    std::lock_guard lock(gMutex);
    sideState(side).hook = std::move(hook);
}

std::optional<AttachmentCacheProperty> evaluate(ItemStackBase const& gun, LogicalSide side,
    std::optional<std::optional<pack::FireMode>> fireMode) {
    auto state = nbt::readGun(gun);
    if (!state) return std::nullopt;
    auto const packsRef = TaczMod::getInstance().gunPacksSnapshot();
    if (!packsRef) return std::nullopt;
    auto const* entry = packsRef->gun(state->gunId);
    if (!entry) return std::nullopt;
    if (fireMode) state->fireMode = *fireMode;
    auto cache = pack::attachmentCache(*packsRef, entry->data, state->attachments, state->fireMode, cacheConfig(side));
    evalCustom(cache, *packsRef, entry->data, state->attachments, gun);
    return cache;
}

void postChangeEvent(Actor& shooter, ItemStackBase const& gun, LogicalSide side,
    std::optional<std::optional<pack::FireMode>> fireMode) {
    // Java: only a gun with a known index gets a new cache; anything else keeps the old one.
    auto state = nbt::readGun(gun);
    if (!state) return;
    if (fireMode) state->fireMode = *fireMode;
    auto cache = evaluate(gun, side, fireMode);
    if (!cache) return;
    // Listeners and the script may call back into IGunOperator; neither runs under the cache lock.
    event::common::AttachmentPropertyEvent event{gun, *cache};
    ll::event::EventBus::getInstance().publish(event);
    ScriptHook hook;
    {
        std::lock_guard lock(gMutex);
        hook = sideState(side).hook;
    }
    if (hook) hook(shooter, gun, *state, *cache);
    std::lock_guard lock(gMutex);
    sideState(side).caches[shooter.getOrCreateUniqueID().rawID] = std::move(*cache);
}

std::optional<AttachmentCacheProperty> cacheOf(Actor const& shooter, LogicalSide side) {
    std::lock_guard lock(gMutex);
    auto& caches = sideState(side).caches;
    auto it = caches.find(const_cast<Actor&>(shooter).getOrCreateUniqueID().rawID);
    if (it == caches.end()) return std::nullopt;
    return it->second;
}

std::optional<AttachmentCacheProperty> cacheOf(int64_t uniqueId, LogicalSide side) {
    std::lock_guard lock(gMutex);
    auto& caches = sideState(side).caches;
    auto it = caches.find(uniqueId);
    if (it == caches.end()) return std::nullopt;
    return it->second;
}

std::optional<AttachmentCacheProperty> cacheOrEvaluate(Actor const& shooter, ItemStackBase const& gun, LogicalSide side) {
    if (auto cache = cacheOf(shooter, side)) return cache;
    return evaluate(gun, side);
}

void update(Actor const& shooter, LogicalSide side, AttachmentCacheProperty cache) {
    std::lock_guard lock(gMutex);
    sideState(side).caches[const_cast<Actor&>(shooter).getOrCreateUniqueID().rawID] = std::move(cache);
}

void erase(int64_t uniqueId, LogicalSide side) {
    std::lock_guard lock(gMutex);
    sideState(side).caches.erase(uniqueId);
}

void clear(LogicalSide side) {
    std::lock_guard lock(gMutex);
    sideState(side).caches.clear();
}

LogicalSide sideOf(Actor const& actor) {
#ifdef TACZ_CLIENT
    if (tacz::client::shooter::worldToken()) {
        auto client = ll::service::getClientInstance();
        // On an integrated host the authoritative ServerPlayer is a separate object from LocalPlayer.
        if (client && reinterpret_cast<Actor const*>(client->getLocalPlayer()) == &actor) return LogicalSide::CLIENT;
    }
#endif
    return LogicalSide::SERVER;
}

} // namespace tacz::api::modifier::internal
