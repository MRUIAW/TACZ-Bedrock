#include "api/AttachmentCacheInternal.h"
#include "api/BuiltInModifiers.h"
#include "api/GunDataConvert.h"
#include "api/ModifierRegistryInternal.h"

#include <algorithm>
#include <mutex>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

#include <nlohmann/json.hpp>

#include "ll/api/event/EventBus.h"

#include "mc/world/actor/Actor.h"
#include "mc/world/item/ItemStackBase.h"

#include "tacz/api/event/common/AttachmentPropertyEvent.h"
#include "tacz/api/modifier/AttachmentPropertyManager.h"

#include "config/RuntimeConfig.h"
#include "gun/AttachmentRules.h"
#include "mod/TaczMod.h"
#include "pack/GunPackLoader.h"

#ifdef TACZ_CLIENT
#include "ll/api/service/TargetedBedrock.h"
#include "mc/client/game/ClientInstance.h"
#include "mc/client/player/LocalPlayer.h"
#include "client/gameplay/ClientShooter.h"
#endif

namespace tacz::api::modifier::internal {
namespace {

struct CacheSource {
    pack::ResourceId              gunId;
    gun::InstalledAttachments     attachments;
    int                           attachmentRevision;
    std::optional<pack::FireMode> fireMode;
};

struct CacheEntry {
    AttachmentCacheProperty    property;
    std::uint64_t              generation;
    std::uint64_t              registryGeneration;
    BuiltInEvalConfig          config;
    std::optional<CacheSource> source;
};

struct SideState {
    std::unordered_map<int64_t, CacheEntry> caches; // by ActorUniqueID
    ScriptHook                              hook;
    // Use a side-wide counter so erased or cleared entries cannot reuse a generation on the next write.
    std::uint64_t generation = 0;
};

std::recursive_mutex gMutex;
SideState            gSides[2];

SideState& sideState(LogicalSide side) { return gSides[side == LogicalSide::CLIENT ? 0 : 1]; }

item::FireMode runtimeReadFireMode(ItemStackBase const& gunItem) {
    auto const state = nbt::readGun(gunItem);
    if (!state || !state->fireMode) return item::FireMode::UNKNOWN;
    return api::internal::toApiFireMode(*state->fireMode);
}

BuiltInEvalConfig runtimeReadConfig(std::optional<LogicalSide> side) {
    bool const useActive = side ? (*side == LogicalSide::CLIENT)
#ifdef TACZ_CLIENT
                                : true;
#else
                                : false;
#endif
    auto const cfg = useActive ? config::activeServerConfig() : config::serverConfig();
    BuiltInEvalConfig out;
    out.damageBaseMultiplier      = static_cast<float>(cfg.damageBaseMultiplier);
    out.headShotBaseMultiplier    = static_cast<float>(cfg.headShotBaseMultiplier);
    out.armorIgnoreBaseMultiplier = static_cast<float>(cfg.armorIgnoreBaseMultiplier);
    out.globalBulletSpeedModifier = static_cast<float>(cfg.globalBulletSpeedModifier);
    out.defaultFireSoundDistance  = cfg.defaultGunFireSoundDistance;
    return out;
}

struct RuntimeHooksRegistrar {
    RuntimeHooksRegistrar() {
        setBuiltInRuntimeHooks({&runtimeReadFireMode, &runtimeReadConfig});
    }
} const gRuntimeHooksRegistrar{};

struct AttachmentJsonSource {
    nlohmann::json const* parsed = nullptr;
    nlohmann::json        ownedParsed;
    std::string           raw;
};

std::vector<AttachmentJsonSource> collectAttachmentJsons(
    gun::InstalledAttachments const& installed,
    resource::GunData const&         gunData,
    pack::GunPackRegistry const*     packs
) {
    std::vector<AttachmentJsonSource> out;
    out.reserve(installed.size());
    for (size_t i = 0; i < installed.size() && i < 6; ++i) {
        if (installed[i].empty() || installed[i] == gun::EmptyAttachment) continue;
        auto const apiId = ResourceLocation::parse(installed[i]);
        if (!apiId) continue;

        // Java AttachmentDataUtils.getAllAttachmentData: check gunData.exclusiveAttachments first.
        if (auto it = gunData.exclusiveAttachments.find(*apiId); it != gunData.exclusiveAttachments.end()) {
            if (!it->second.rawJson.empty()) {
                auto parsed = nlohmann::json::parse(it->second.rawJson, nullptr, false);
                if (!parsed.is_discarded() && parsed.is_object()) {
                    AttachmentJsonSource src;
                    src.ownedParsed = std::move(parsed);
                    src.parsed      = &src.ownedParsed;
                    src.raw         = it->second.rawJson;
                    out.push_back(std::move(src));
                    continue;
                }
            }
            // Allow caller-constructed AttachmentData with weight/extendedMagLevel even without rawJson.
            if (it->second.weight != 0.0f || it->second.extendedMagLevel != 0) {
                nlohmann::json synthetic = nlohmann::json::object();
                if (it->second.weight != 0.0f) synthetic["weight"] = it->second.weight;
                if (it->second.extendedMagLevel != 0) synthetic["extended_mag_level"] = it->second.extendedMagLevel;
                AttachmentJsonSource src;
                src.raw         = synthetic.dump();
                src.ownedParsed = std::move(synthetic);
                src.parsed      = &src.ownedParsed;
                out.push_back(std::move(src));
            }
            continue;
        }

        if (!packs) continue;
        auto const packId = pack::ResourceId::parse(installed[i]);
        auto const* entry = packId ? packs->attachment(*packId) : nullptr;
        if (!entry) continue;
        if (entry->index.type != gun::AttachmentTypes[i].serialized
            && entry->index.type != gun::AttachmentTypes[i].constant) {
            continue;
        }
        if (!entry->data.raw.is_object()) continue;
        AttachmentJsonSource src;
        src.parsed = &entry->data.raw;
        src.raw    = entry->data.raw.dump();
        out.push_back(std::move(src));
    }
    return out;
}

} // namespace

void setScriptHook(LogicalSide side, ScriptHook hook) {
    std::lock_guard lock(gMutex);
    sideState(side).hook = std::move(hook);
}

std::optional<AttachmentCacheProperty> evaluate(
    ItemStackBase const&                         gun,
    LogicalSide                                  side,
    std::optional<std::optional<pack::FireMode>> fireMode
) {
    auto state = nbt::readGun(gun);
    if (!state) return std::nullopt;
    auto const packsRef = TaczMod::getInstance().gunPacksSnapshot();
    if (!packsRef) return std::nullopt;
    auto const* entry = packsRef->gun(state->gunId);
    if (!entry) return std::nullopt;

    std::optional<item::FireMode> modeOverride;
    if (fireMode) {
        modeOverride = *fireMode ? api::internal::toApiFireMode(**fireMode) : item::FireMode::UNKNOWN;
    }
    ScopedEvalContext const scope{side, modeOverride};
    auto const              apiGunData = api::internal::toApiGunData(entry->data);
    AttachmentCacheProperty cache;
    cache.eval(gun, apiGunData);
    return cache;
}

void postChangeEvent(
    Actor&                                       shooter,
    ItemStackBase const&                         gun,
    LogicalSide                                  side,
    std::optional<std::optional<pack::FireMode>> fireMode
) {
    // Java: only a gun with a known index gets a new cache; anything else keeps the old one.
    auto state = nbt::readGun(gun);
    if (!state) return;
    if (fireMode) state->fireMode = *fireMode;
    auto const registryGeneration = modifierRegistryGeneration();
    auto const evalConfig         = runtimeReadConfig(side);
    auto       cache              = evaluate(gun, side, fireMode);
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
    auto&           stored = sideState(side);
    stored.caches.insert_or_assign(
        shooter.getOrCreateUniqueID().rawID,
        CacheEntry{
            std::move(*cache),
            ++stored.generation,
            registryGeneration,
            evalConfig,
            CacheSource{state->gunId, state->attachments, state->attachmentRevision, state->fireMode},
        }
    );
}

std::optional<AttachmentCacheProperty> cacheOf(Actor const& shooter, LogicalSide side) {
    return cacheOf(const_cast<Actor&>(shooter).getOrCreateUniqueID().rawID, side);
}

std::optional<AttachmentCacheProperty> cacheOf(int64_t uniqueId, LogicalSide side) {
    std::lock_guard lock(gMutex);
    auto&           caches = sideState(side).caches;
    auto            it     = caches.find(uniqueId);
    if (it == caches.end()) return std::nullopt;
    return it->second.property;
}

std::uint64_t cacheGeneration(int64_t uniqueId, LogicalSide side) {
    std::lock_guard lock(gMutex);
    auto const&     caches = sideState(side).caches;
    auto            it     = caches.find(uniqueId);
    return it == caches.end() ? 0 : it->second.generation;
}

std::optional<AttachmentCacheProperty> cacheForGun(
    int64_t                  uniqueId,
    LogicalSide              side,
    nbt::GunItemState const& state,
    std::optional<pack::FireMode> mode,
    std::uint64_t            registryGeneration
) {
    std::lock_guard lock(gMutex);
    auto const&     caches = sideState(side).caches;
    auto            it     = caches.find(uniqueId);
    if (it == caches.end() || it->second.registryGeneration != registryGeneration
        || it->second.config != runtimeReadConfig(side)) {
        return std::nullopt;
    }
    auto const& source = it->second.source;
    if (source
        && (source->gunId != state.gunId || source->attachments != state.attachments
            || source->attachmentRevision != state.attachmentRevision || source->fireMode != mode)) {
        return std::nullopt;
    }
    return it->second.property;
}

std::optional<AttachmentCacheProperty> cacheOrEvaluate(Actor const& shooter, ItemStackBase const& gun, LogicalSide side) {
    if (auto cache = cacheOf(shooter, side)) return cache;
    return evaluate(gun, side);
}

void update(Actor const& shooter, LogicalSide side, AttachmentCacheProperty cache) {
    auto const      registryGeneration = modifierRegistryGeneration();
    auto const      evalConfig         = runtimeReadConfig(side);
    std::lock_guard lock(gMutex);
    auto&           stored = sideState(side);
    stored.caches.insert_or_assign(
        const_cast<Actor&>(shooter).getOrCreateUniqueID().rawID,
        CacheEntry{std::move(cache), ++stored.generation, registryGeneration, evalConfig, std::nullopt}
    );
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

void AttachmentCacheProperty::eval(ItemStackBase const& gunItem, resource::GunData const& gunData) {
    auto const state = nbt::readGun(gunItem);
    if (!state) return;

    custom.clear();
    auto const packsRef = TaczMod::getInstance().gunPacksSnapshot();
    auto const sources  = internal::collectAttachmentJsons(state->attachments, gunData, packsRef.get());

    // Exact Java AttachmentCacheProperty.eval(ItemStack, GunData) flow over every registered modifier.
    for (auto const& modifier : AttachmentPropertyManager::getAllModifiers()) {
        if (!modifier) continue;
        auto const id       = modifier->getId();
        std::any   value    = modifier->initCacheErased(gunItem, gunData);
        auto const optional = modifier->getOptionalFieldList();

        std::vector<std::string> jsons;
        jsons.reserve(sources.size());
        for (auto const& src : sources) {
            if (!src.parsed) continue;
            bool match = src.parsed->contains(id);
            if (!match) {
                for (auto const& field : optional) {
                    if (src.parsed->contains(field)) {
                        match = true;
                        break;
                    }
                }
            }
            if (match) jsons.push_back(src.raw);
        }
        if (!jsons.empty()) {
            modifier->evalErased(jsons, value);
        }
        setAnyCache(id, std::move(value));
    }
}

void AttachmentPropertyManager::postChangeEvent(Actor& shooter, ItemStackBase const& gun) {
    internal::postChangeEvent(shooter, gun, internal::sideOf(shooter));
}

} // namespace tacz::api::modifier
