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
#include "pack/GunPackLoader.h"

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

    auto const* packs = &::tacz::TaczMod::getInstance().gunPacks();
    auto const* entry = packs->gun(state->gunId);
    if (!entry) return snap;

    auto const& data = entry->data;
    snap.valid       = true;

    int const baseRpm = ::tacz::gun::roundsPerMinute(data, state->fireMode);
    auto      dmg     = ::tacz::gun::BulletDamage::from(data, state->fireMode);
    float     baseDmg = dmg.table.empty() ? data.bullet.damage : dmg.table.front().damage;
    float     baseSpd = data.bullet.speed;
    if (auto const* adj = data.fireModeAdjustFor(state->fireMode)) {
        baseSpd += adj->speed;
    }

    std::vector<::tacz::gun::StaticModifier> rpmMods;
    std::vector<::tacz::gun::StaticModifier> dmgMods;
    std::vector<::tacz::gun::StaticModifier> rangeMods;
    std::vector<::tacz::gun::StaticModifier> headshotMods;
    std::vector<::tacz::gun::StaticModifier> armorMods;
    std::vector<::tacz::gun::StaticModifier> speedMods;
    std::vector<::tacz::gun::StaticModifier> adsMods;
    std::vector<::tacz::gun::StaticModifier> weightMods;
    std::vector<::tacz::gun::StaticModifier> silenceDistMods;

    int  extMagLevel    = 0;
    bool silenced       = false;
    float extraWeight   = 0.0f;

    CompoundTag const*     tag  = gun.mUserData.get();
    ::tacz::gun::NbtReader read = [tag](std::vector<std::string> const& path, std::string const& key, int mode) {
        return ::tacz::nbt::readNbt(tag, path, key, mode);
    };
    auto installed = ::tacz::gun::readInstalledAttachments(&data.allowAttachmentTypes, read);
    for (auto const& attIdStr : installed) {
        if (attIdStr.empty()) continue;
        auto attId = ::tacz::pack::ResourceId::parse(attIdStr);
        if (!attId) continue;
        auto const* attEntry = packs->attachment(*attId);
        if (!attEntry) continue;

        auto const& attData = attEntry->data;
        extraWeight += attData.weight;
        if (attData.extendedMagLevel > extMagLevel) {
            extMagLevel = attData.extendedMagLevel;
        }
        auto const& raw = attData.raw;
        if (::tacz::gun::useSilenceSound(&raw)) silenced = true;

        auto pushIfActive = [](std::vector<::tacz::gun::StaticModifier>& list, ::tacz::gun::StaticModifier const& m) {
            if (m.addend != 0.0 || m.percent != 0.0 || m.multiplier != 1.0 || m.scripted) {
                list.push_back(m);
            }
        };
        pushIfActive(rpmMods, ::tacz::gun::propertyModifier(raw, "rpm", "rpm_addend"));
        pushIfActive(dmgMods, ::tacz::gun::propertyModifier(raw, "damage", "damage_addend"));
        pushIfActive(rangeMods, ::tacz::gun::propertyModifier(raw, "effective_range", "effective_range_addend"));
        pushIfActive(headshotMods, ::tacz::gun::propertyModifier(raw, "head_shot", "head_shot_addend"));
        pushIfActive(armorMods, ::tacz::gun::propertyModifier(raw, "armor_ignore", "armor_ignore_addend"));
        pushIfActive(speedMods, ::tacz::gun::propertyModifier(raw, "ammo_speed", "ammo_speed_addend"));
        pushIfActive(adsMods, ::tacz::gun::propertyModifier(raw, "ads", "ads_addend"));
        pushIfActive(weightMods, ::tacz::gun::propertyModifier(raw, "weight_modifier", "weight"));
        pushIfActive(silenceDistMods, ::tacz::gun::silenceDistanceModifier(&raw));
    }

    snap.rpm = std::clamp(
        ::tacz::gun::roundToInt(::tacz::gun::evaluateModifiers(baseRpm, rpmMods)),
        1,
        1200
    );
    snap.damage = std::max(0.0f, static_cast<float>(::tacz::gun::evaluateModifiers(baseDmg, dmgMods)));
    snap.effectiveRange =
        std::max(0.0f, static_cast<float>(::tacz::gun::evaluateModifiers(dmg.effectiveRange, rangeMods)));
    snap.headshotMultiplier =
        std::max(0.0f, static_cast<float>(::tacz::gun::evaluateModifiers(dmg.headShot, headshotMods)));
    snap.armorIgnore = std::clamp(
        static_cast<float>(::tacz::gun::evaluateModifiers(dmg.armorIgnore, armorMods)),
        0.0f,
        1.0f
    );
    snap.ammoSpeed = std::max(0.0f, static_cast<float>(::tacz::gun::evaluateModifiers(baseSpd, speedMods)));
    snap.aimTime   = std::max(0.0f, static_cast<float>(::tacz::gun::evaluateModifiers(data.aimTime, adsMods)));
    snap.weight =
        std::max(0.0f, static_cast<float>(::tacz::gun::evaluateModifiers(data.weight + extraWeight, weightMods)));
    snap.useSilenceSound = silenced;
    int const baseSoundDist =
        silenced ? ::tacz::gun::DefaultGunSilenceSoundDistance : ::tacz::gun::DefaultGunFireSoundDistance;
    snap.silenceDistance = std::max(
        0,
        ::tacz::gun::roundToInt(::tacz::gun::evaluateModifiers(baseSoundDist, silenceDistMods))
    );
    snap.maxAmmoCount = ::tacz::gun::attachmentCapacity(data, extMagLevel);
    return snap;
}

void AttachmentPropertyManager::postChangeEvent(Actor& /*shooter*/, ItemStackBase const& /*gun*/) {
    // Bedrock evaluates attachment modifiers directly from gun NBT and pack data on demand,
    // so no stale per-entity cache invalidation is required.
}

} // namespace tacz::api::modifier
