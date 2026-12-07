#pragma once

#include <cstdint>
#include <functional>
#include <optional>

#include "tacz/api/LogicalSide.h"
#include "tacz/api/modifier/AttachmentCacheProperty.h"

#include "nbt/GunItem.h"
#include "pack/GunData.h"

class Actor;
class ItemStackBase;

// The per-shooter AttachmentCacheProperty of each logical side (Java IGunOperator.getCacheProperty /
// updateCacheProperty). AttachmentPropertyManager.postChangeEvent rebuilds it, as in Java.
namespace tacz::api::modifier::internal {

// The gun script's modify_cached_property step, installed by each side's gameplay layer.
using ScriptHook = std::function<void(Actor&, ItemStackBase const&, nbt::GunItemState const&, AttachmentCacheProperty&)>;
void setScriptHook(LogicalSide side, ScriptHook hook);

// AttachmentPropertyManager.postChangeEvent: evaluate, post AttachmentPropertyEvent, run the script hook,
// store. `fireMode` stands in for a client-predicted mode not yet written to the item.
void postChangeEvent(Actor& shooter, ItemStackBase const& gun, LogicalSide side,
    std::optional<std::optional<pack::FireMode>> fireMode = std::nullopt);

[[nodiscard]] std::optional<AttachmentCacheProperty> cacheOf(Actor const& shooter, LogicalSide side);
[[nodiscard]] std::optional<AttachmentCacheProperty> cacheOf(int64_t uniqueId, LogicalSide side);
[[nodiscard]] std::uint64_t cacheGeneration(int64_t uniqueId, LogicalSide side);
// Same cache as IGunOperator.getCacheProperty, filtered for the refit screen's displayed gun and registry.
[[nodiscard]] std::optional<AttachmentCacheProperty> cacheForGun(int64_t uniqueId, LogicalSide side,
    nbt::GunItemState const& state, std::optional<pack::FireMode> mode, std::uint64_t registryGeneration);
// The stored cache, or (before any postChangeEvent reached this shooter) a fresh evaluation of gun.
[[nodiscard]] std::optional<AttachmentCacheProperty> cacheOrEvaluate(Actor const& shooter, ItemStackBase const& gun, LogicalSide side);
void update(Actor const& shooter, LogicalSide side, AttachmentCacheProperty cache);
void erase(int64_t uniqueId, LogicalSide side);
void clear(LogicalSide side);

// AttachmentCacheProperty.eval only (built-in and registered modifiers), no event, no script, no store.
[[nodiscard]] std::optional<AttachmentCacheProperty> evaluate(ItemStackBase const& gun, LogicalSide side,
    std::optional<std::optional<pack::FireMode>> fireMode = std::nullopt);

// Side of an actor for the public API: the client's local player is CLIENT, everything else SERVER.
[[nodiscard]] LogicalSide sideOf(Actor const& actor);

} // namespace tacz::api::modifier::internal
