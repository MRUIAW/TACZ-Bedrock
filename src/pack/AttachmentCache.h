#pragma once
#include <algorithm>
#include <cmath>
#include <optional>
#include <vector>

#include "tacz/api/modifier/AttachmentCacheProperty.h"
#include "pack/AttachmentEffects.h"

// AttachmentCacheProperty.eval for the built-in modifiers of AttachmentPropertyManager.registerModifier:
// every value is the modifier's initCache with the installed attachments' modifiers evaluated on it.
// Raw values, unclamped, as Java keeps them; readers clamp.
namespace tacz::pack {

struct CacheConfig {
    gun::DamageConfig damage;
    int               defaultFireSoundDistance = gun::DefaultGunFireSoundDistance;
};

inline api::modifier::InaccuracyType toApi(InaccuracyType type) {
    return static_cast<api::modifier::InaccuracyType>(static_cast<int>(type));
}
inline api::modifier::ExplosionData toApi(ExplosionData const& e) {
    return {e.explode, e.radius, e.damage, e.knockback, e.destroyBlock, e.delay};
}
inline ExplosionData toPack(api::modifier::ExplosionData const& e) {
    return {e.explode, e.radius, e.damage, e.knockback, e.destroyBlock, e.delay};
}
inline api::modifier::GunRecoilPushData toApi(GunRecoilPushData const& p) {
    return {p.groundStrength, p.airStrength, p.sneakStrength, p.crawlStrength, p.perProjectile, p.projectileMultiplier};
}
inline GunRecoilPushData toPack(api::modifier::GunRecoilPushData const& p) {
    GunRecoilPushData out;
    out.groundStrength       = p.groundStrength;
    out.airStrength          = p.airStrength;
    out.sneakStrength        = p.sneakStrength;
    out.crawlStrength        = p.crawlStrength;
    out.perProjectile        = p.perProjectile;
    out.projectileMultiplier = p.projectileMultiplier;
    return out;
}
inline MoveSpeed toPack(api::modifier::MoveSpeed const& m) { return {m.baseMultiplier, m.aimMultiplier, m.reloadMultiplier}; }
inline std::vector<api::modifier::Modifier> toApi(std::vector<gun::StaticModifier> const& modifiers) {
    std::vector<api::modifier::Modifier> out;
    out.reserve(modifiers.size());
    for (auto const& m : modifiers) out.push_back({m.addend, m.percent, m.multiplier, m.function});
    return out;
}
// RecoilModifier.getMaxInGunRecoilKeyFrame: the larger magnitude of the first keyframe, 0 without frames.
inline float maxRecoilKeyFrame(std::vector<RecoilKeyFrame> const& frames) {
    if (frames.empty() || frames.front().value.size() < 2) return 0;
    return std::max(std::abs(frames.front().value[0]), std::abs(frames.front().value[1]));
}

inline api::modifier::AttachmentCacheProperty attachmentCache(GunPackRegistry const& packs, GunData const& data,
    gun::InstalledAttachments const& installed, std::optional<FireMode> mode, CacheConfig const& config = {}) {
    namespace am = api::modifier;
    am::AttachmentCacheProperty c;
    auto eval = [&](double base, std::string_view key, std::string_view legacy = {}) {
        return static_cast<float>(attachmentProperty(packs, data, installed, base, key, legacy));
    };
    auto const* adjust = data.fireModeAdjustFor(mode);
    auto const& extra  = data.bullet.extraDamage;
    c.ads       = eval(data.aimTime, "ads", "ads_addend");
    c.ammoSpeed = eval(data.bullet.speed + (adjust ? adjust->speed : 0.f), "ammo_speed");
    c.armorIgnore = eval(((extra ? extra->armorIgnore : 0.f) + (adjust ? adjust->armorIgnore : 0.f))
        * config.damage.armorIgnoreBase, "armor_ignore");
    for (auto const& pair : gun::damageTable(data, mode, config.damage)) c.damage.push_back({pair.distance, eval(pair.damage, "damage")});
    c.effectiveRange = eval(gun::effectiveRange(data), "effective_range");
    if (auto explosion = attachmentExplosion(packs, data, installed)) c.explosion = toApi(*explosion);
    else c.explosion = toApi(data.bullet.explosion.value_or(ExplosionData{false, 0.5f, 2.0f, false, false, 30.0f}));
    c.headShot = eval(((extra ? extra->headShotMultiplier : 0.f) + (adjust ? adjust->headShotMultiplier : 0.f))
        * config.damage.headShotBase, "head_shot");
    auto ignite = attachmentIgnite(packs, data, installed);
    c.ignite    = {ignite.entity, ignite.block};
    for (auto type : {InaccuracyType::Stand, InaccuracyType::Move, InaccuracyType::Sneak, InaccuracyType::Lie, InaccuracyType::Aim})
        c.inaccuracy[toApi(type)] = attachmentInaccuracy(packs, data, installed, type, gun::inaccuracy(data, mode, type));
    c.knockback = eval(data.bullet.knockback + (adjust ? adjust->knockback : 0.f), "knockback");
    c.pierce    = gun::roundToInt(attachmentProperty(packs, data, installed, data.bullet.pierce, "pierce"));
    if (auto push = attachmentRecoilPush(packs, data, installed)) c.recoilPush = toApi(*push);
    c.recoil = am::ParameterizedCachePair<float, float>::of(
        toApi(attachmentRecoil(packs, data, installed, "pitch")), toApi(attachmentRecoil(packs, data, installed, "yaw")),
        maxRecoilKeyFrame(data.recoil.pitch), maxRecoilKeyFrame(data.recoil.yaw));
    c.rpm = attachmentRpm(packs, data, installed, mode);
    std::vector<gun::StaticModifier> silence;
    for (size_t i = 0; i < installed.size(); ++i) if (!installed[i].empty())
        if (auto raw = attachmentEffectData(packs, data, installed, i)) silence.push_back(gun::silenceDistanceModifier(raw));
    c.silence   = {gun::roundToInt(gun::evaluateModifiers(config.defaultFireSoundDistance, silence)),
        attachmentUseSilenceSound(packs, data, installed)};
    c.weight    = attachmentWeight(packs, data, installed);
    auto speed  = attachmentMoveSpeed(packs, data, installed);
    c.moveSpeed = {speed.base, speed.aim, speed.reload};
    return c;
}

// EntityKineticBullet's damage fields from the cache: armor ignore 0..1, head shot >= 0.
inline gun::BulletDamage cacheBulletDamage(api::modifier::AttachmentCacheProperty const& c, int pellets) {
    gun::BulletDamage d;
    for (auto const& pair : c.damage) d.table.push_back({pair.distance, pair.damage});
    d.effectiveRange = c.effectiveRange;
    d.headShot       = std::max(c.headShot, 0.f);
    d.armorIgnore    = std::clamp(c.armorIgnore, 0.f, 1.f);
    d.pelletModifier = pellets > 1 ? 1.0f / static_cast<float>(pellets) : 1.0f;
    return d;
}

inline float cacheInaccuracy(api::modifier::AttachmentCacheProperty const& c, InaccuracyType type, float fallback) {
    auto it = c.inaccuracy.find(toApi(type));
    return it == c.inaccuracy.end() ? fallback : it->second;
}

} // namespace tacz::pack
