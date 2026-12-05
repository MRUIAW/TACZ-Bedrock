#include "tacz/api/modifier/AttachmentPropertyManager.h"
#include "tacz/api/modifier/ParameterizedCache.h"

#include <algorithm>
#include <cmath>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

#include "mc/world/item/ItemStackBase.h"

#include "gun/AttachmentEffects.h"
#include "gun/GunStats.h"
#include "gun/InstalledAttachments.h"
#include "lua/ModifierScript.h"
#include "mod/TaczMod.h"
#include "nbt/GunItem.h"
#include "pack/AttachmentEffects.h"
#include "pack/GunPackLoader.h"
#include "api/AttachmentCacheInternal.h"

namespace tacz::api::modifier {

namespace {

std::mutex                                                                   gModifierMutex;
std::unordered_map<std::string, std::shared_ptr<IAttachmentModifierBase>>   gModifiers;

::tacz::gun::StaticModifier toStaticModifier(Modifier const& m) {
    ::tacz::gun::StaticModifier s;
    s.addend     = m.addend;
    s.percent    = m.percent;
    s.multiplier = m.multiplier;
    s.scripted   = !m.function.empty();
    s.function   = m.function;
    return s;
}

} // namespace

namespace detail {

double evalModifierScripts(
    double                          currentValue,
    double                          defaultValue,
    std::vector<std::string> const& scripts
) {
    double value = currentValue;
    for (auto const& script : scripts) {
        if (!script.empty()) {
            value = ::tacz::lua::evalModifierScript(script, value, defaultValue);
        }
    }
    return std::isfinite(value) ? value : defaultValue;
}

} // namespace detail

void AttachmentPropertyManager::registerModifier(std::shared_ptr<IAttachmentModifierBase> modifier) {
    if (!modifier) return;
    std::string id = modifier->getId();
    if (id.empty()) return;
    std::lock_guard lock(gModifierMutex);
    gModifiers[std::move(id)] = std::move(modifier);
}

bool AttachmentPropertyManager::unregisterModifier(std::string_view id) {
    std::lock_guard lock(gModifierMutex);
    return gModifiers.erase(std::string(id)) > 0;
}

std::shared_ptr<IAttachmentModifierBase> AttachmentPropertyManager::getModifier(std::string_view id) {
    std::lock_guard lock(gModifierMutex);
    auto            it = gModifiers.find(std::string(id));
    return it == gModifiers.end() ? nullptr : it->second;
}

std::vector<std::shared_ptr<IAttachmentModifierBase>> AttachmentPropertyManager::getAllModifiers() {
    std::lock_guard                                       lock(gModifierMutex);
    std::vector<std::shared_ptr<IAttachmentModifierBase>> result;
    result.reserve(gModifiers.size());
    for (auto const& [_, mod] : gModifiers) {
        result.push_back(mod);
    }
    return result;
}

double AttachmentPropertyManager::eval(std::vector<Modifier> const& modifiers, double defaultValue) {
    if (modifiers.empty()) return defaultValue;
    std::vector<::tacz::gun::StaticModifier> converted;
    converted.reserve(modifiers.size());
    for (auto const& m : modifiers) {
        converted.push_back(toStaticModifier(m));
    }
    return ::tacz::gun::evaluateModifiers(defaultValue, converted);
}

double AttachmentPropertyManager::eval(Modifier const& modifier, double defaultValue) {
    return eval(std::vector<Modifier>{modifier}, defaultValue);
}

GunModifierSnapshot AttachmentPropertyManager::computeGunSnapshot(ItemStackBase const& gun) {
    GunModifierSnapshot snap;
    auto                state = ::tacz::nbt::readGun(gun);
    if (!state) return snap;

    auto const packsRef = ::tacz::TaczMod::getInstance().gunPacksSnapshot();
    if (!packsRef) return snap;
    auto const& packs = *packsRef;
    auto const* entry = packs.gun(state->gunId);
    if (!entry) return snap;

    auto const& data      = entry->data;
    auto const& installed = state->attachments;
    snap.valid            = true;

    // The same AttachmentCacheProperty.eval as postChangeEvent (no event, no script), with the readers' clamps.
    auto const cache = internal::evaluate(gun, api::LogicalSide::SERVER);
    if (!cache) return GunModifierSnapshot{};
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
    snap.maxAmmoCount =
        ::tacz::gun::attachmentCapacity(data, ::tacz::pack::attachmentMagLevel(packs, data, installed));
    return snap;
}

void AttachmentPropertyManager::postChangeEvent(Actor& shooter, ItemStackBase const& gun) {
    internal::postChangeEvent(shooter, gun, internal::sideOf(shooter));
}

} // namespace tacz::api::modifier
