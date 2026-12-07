#include "api/AttachmentCacheInternal.h"
#include "api/ModifierRegistryInternal.h"

#include <algorithm>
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
#include "pack/AttachmentEffects.h"

#ifdef TACZ_CLIENT
#include "ll/api/service/TargetedBedrock.h"
#include "mc/client/game/ClientInstance.h"
#include "mc/client/player/LocalPlayer.h"
#include "client/gameplay/ClientShooter.h"
#endif

namespace tacz::api::modifier::internal {
namespace {

struct CacheSource {
    pack::ResourceId gunId;
    gun::InstalledAttachments attachments;
    int attachmentRevision;
    std::optional<pack::FireMode> fireMode;
};

struct CacheEntry {
    AttachmentCacheProperty property;
    std::uint64_t generation;
    std::uint64_t registryGeneration;
    std::optional<CacheSource> source;
};

struct SideState {
    std::unordered_map<int64_t, CacheEntry> caches; // by ActorUniqueID
    ScriptHook hook;
    // Use a side-wide counter so erased or cleared entries cannot reuse a generation on the next write.
    std::uint64_t generation = 0;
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
    auto const registryGeneration = modifierRegistryGeneration();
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
    auto& stored = sideState(side);
    stored.caches.insert_or_assign(shooter.getOrCreateUniqueID().rawID, CacheEntry{
        std::move(*cache), ++stored.generation, registryGeneration,
        CacheSource{state->gunId, state->attachments, state->attachmentRevision, state->fireMode}});
}

std::optional<AttachmentCacheProperty> cacheOf(Actor const& shooter, LogicalSide side) {
    return cacheOf(const_cast<Actor&>(shooter).getOrCreateUniqueID().rawID, side);
}

std::optional<AttachmentCacheProperty> cacheOf(int64_t uniqueId, LogicalSide side) {
    std::lock_guard lock(gMutex);
    auto& caches = sideState(side).caches;
    auto it = caches.find(uniqueId);
    if (it == caches.end()) return std::nullopt;
    return it->second.property;
}

std::uint64_t cacheGeneration(int64_t uniqueId, LogicalSide side) {
    std::lock_guard lock(gMutex);
    auto const& caches = sideState(side).caches;
    auto it = caches.find(uniqueId);
    return it == caches.end() ? 0 : it->second.generation;
}

std::optional<AttachmentCacheProperty> cacheForGun(int64_t uniqueId, LogicalSide side,
    nbt::GunItemState const& state, std::optional<pack::FireMode> mode, std::uint64_t registryGeneration) {
    std::lock_guard lock(gMutex);
    auto const& caches = sideState(side).caches;
    auto it = caches.find(uniqueId);
    if (it == caches.end() || it->second.registryGeneration != registryGeneration) return std::nullopt;
    auto const& source = it->second.source;
    if (source && (source->gunId != state.gunId || source->attachments != state.attachments
        || source->attachmentRevision != state.attachmentRevision || source->fireMode != mode)) return std::nullopt;
    return it->second.property;
}

std::optional<AttachmentCacheProperty> cacheOrEvaluate(Actor const& shooter, ItemStackBase const& gun, LogicalSide side) {
    if (auto cache = cacheOf(shooter, side)) return cache;
    return evaluate(gun, side);
}

void update(Actor const& shooter, LogicalSide side, AttachmentCacheProperty cache) {
    auto const registryGeneration = modifierRegistryGeneration();
    std::lock_guard lock(gMutex);
    auto& stored = sideState(side);
    stored.caches.insert_or_assign(const_cast<Actor&>(shooter).getOrCreateUniqueID().rawID,
        CacheEntry{std::move(cache), ++stored.generation, registryGeneration, std::nullopt});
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

namespace tacz::api::modifier {

GunModifierSnapshot AttachmentPropertyManager::computeGunSnapshot(ItemStackBase const& gun) {
    GunModifierSnapshot snap;
    auto state = nbt::readGun(gun);
    if (!state) return snap;
    auto const packs = TaczMod::getInstance().gunPacksSnapshot();
    if (!packs) return snap;
    auto const* entry = packs->gun(state->gunId);
    if (!entry) return snap;

    // The same AttachmentCacheProperty.eval as postChangeEvent (no event, no script), with the readers' clamps.
    auto const cache = internal::evaluate(gun, LogicalSide::SERVER);
    if (!cache) return snap;
    snap.valid              = true;
    snap.rpm                = std::clamp(cache->rpm, 1, 1200);
    snap.damage             = cache->damage.empty() ? 0.0f : std::max(0.0f, cache->damage.front().damage);
    snap.effectiveRange     = std::max(0.0f, cache->effectiveRange);
    snap.headshotMultiplier = std::max(0.0f, cache->headShot);
    snap.armorIgnore        = std::clamp(cache->armorIgnore, 0.0f, 1.0f);
    snap.ammoSpeed          = std::max(0.0f, cache->ammoSpeed);
    snap.aimTime            = std::max(0.0f, cache->ads);
    snap.weight             = std::max(0.0f, cache->weight);
    snap.useSilenceSound    = cache->silence.second;
    snap.silenceDistance    = cache->silence.first;
    snap.maxAmmoCount = gun::attachmentCapacity(entry->data, pack::attachmentMagLevel(*packs, entry->data, state->attachments));
    return snap;
}

void AttachmentPropertyManager::postChangeEvent(Actor& shooter, ItemStackBase const& gun) {
    internal::postChangeEvent(shooter, gun, internal::sideOf(shooter));
}

} // namespace tacz::api::modifier
