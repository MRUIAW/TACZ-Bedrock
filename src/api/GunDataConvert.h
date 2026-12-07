#pragma once

#include <array>
#include <string>

#include <nlohmann/json.hpp>

#include "gun/AttachmentRules.h"
#include "pack/AttachmentData.h"
#include "pack/GunData.h"
#include "tacz/api/resource/AttachmentData.h"
#include "tacz/api/resource/GunData.h"

namespace tacz::api::internal {

inline ResourceLocation toApiId(pack::ResourceId const& id) { return ResourceLocation{id.ns, id.path}; }

inline item::FireMode toApiFireMode(pack::FireMode mode) {
    switch (mode) {
    case pack::FireMode::Auto:
        return item::FireMode::AUTO;
    case pack::FireMode::Semi:
        return item::FireMode::SEMI;
    case pack::FireMode::Burst:
        return item::FireMode::BURST;
    }
    return item::FireMode::UNKNOWN;
}

inline resource::Bolt toApiBolt(std::optional<pack::Bolt> bolt) {
    if (!bolt) return resource::Bolt::OPEN_BOLT;
    switch (*bolt) {
    case pack::Bolt::OpenBolt:
        return resource::Bolt::OPEN_BOLT;
    case pack::Bolt::ClosedBolt:
        return resource::Bolt::CLOSED_BOLT;
    case pack::Bolt::ManualAction:
        return resource::Bolt::MANUAL_ACTION;
    }
    return resource::Bolt::OPEN_BOLT;
}

inline resource::FeedType toApiFeedType(std::optional<pack::FeedType> type) {
    if (!type) return resource::FeedType::MAGAZINE;
    switch (*type) {
    case pack::FeedType::Magazine:
        return resource::FeedType::MAGAZINE;
    case pack::FeedType::Manual:
        return resource::FeedType::MANUAL;
    case pack::FeedType::Fuel:
        return resource::FeedType::FUEL;
    case pack::FeedType::Inventory:
        return resource::FeedType::INVENTORY;
    }
    return resource::FeedType::MAGAZINE;
}

inline resource::ChargeType toApiChargeType(std::optional<pack::ChargeType> type) {
    if (!type) return resource::ChargeType::AUTO;
    switch (*type) {
    case pack::ChargeType::Auto:
        return resource::ChargeType::AUTO;
    case pack::ChargeType::Hold:
        return resource::ChargeType::HOLD;
    case pack::ChargeType::Delay:
        return resource::ChargeType::DELAY;
    }
    return resource::ChargeType::AUTO;
}

inline resource::InaccuracyType toApiInaccuracyType(pack::InaccuracyType type) {
    return static_cast<resource::InaccuracyType>(static_cast<uint8_t>(type));
}

inline resource::AttachmentMeleeData toApiAttachmentMelee(pack::AttachmentMeleeData const& src) {
    resource::AttachmentMeleeData out;
    out.distance   = src.distance;
    out.rangeAngle = src.rangeAngle;
    out.cooldown   = src.cooldown;
    out.damage     = src.damage;
    out.knockback  = src.knockback;
    out.prep       = src.prep;
    if (src.effects) {
        for (auto const& e : *src.effects) {
            if (!e) continue;
            resource::AttachmentMeleeEffectData eff;
            if (e->id) eff.id = toApiId(*e->id);
            eff.time          = e->time;
            eff.amplifier     = e->amplifier;
            eff.hideParticles = e->hideParticles;
            out.effects.push_back(std::move(eff));
        }
    }
    return out;
}

inline resource::AttachmentData toApiAttachmentData(pack::AttachmentData const& src) {
    resource::AttachmentData out;
    out.weight           = src.weight;
    out.extendedMagLevel = src.extendedMagLevel;
    out.flashHider       = src.flashHider;
    out.smokeHider       = src.smokeHider;
    out.smokeSpeedScale  = src.smokeSpeedScale;
    out.smokeCountScale  = src.smokeCountScale;
    out.smokeSpreadAngle = src.smokeSpreadAngle;
    out.smokeSpread      = src.smokeSpread;
    if (src.melee) out.meleeData = toApiAttachmentMelee(*src.melee);
    if (src.raw.is_object()) out.rawJson = src.raw.dump();
    return out;
}

inline resource::AttachmentData attachmentDataFromExclusiveJson(nlohmann::json const& obj) {
    resource::AttachmentData out;
    if (!obj.is_object()) return out;
    auto optFloat = [&](char const* key) -> std::optional<float> {
        auto it = obj.find(key);
        if (it != obj.end() && it->is_number()) return it->get<float>();
        return std::nullopt;
    };
    if (auto v = optFloat("weight")) out.weight = *v;
    if (auto it = obj.find("extended_mag_level"); it != obj.end() && it->is_number_integer()) {
        out.extendedMagLevel = it->get<int>();
    }
    out.flashHider       = optFloat("flash_hider");
    out.smokeHider       = optFloat("smoke_hider");
    out.smokeSpeedScale  = optFloat("smoke_speed_scale");
    out.smokeCountScale  = optFloat("smoke_count_scale");
    out.smokeSpreadAngle = optFloat("smoke_spread_angle");
    out.smokeSpread      = optFloat("smoke_spread");
    out.rawJson          = obj.dump();
    return out;
}

inline resource::GunData toApiGunData(pack::GunData const& src) {
    resource::GunData out;
    if (src.ammoId) out.ammoId = toApiId(*src.ammoId);
    out.ammoAmount            = src.ammoAmount;
    out.extendedMagAmmoAmount = src.extendedMagAmmoAmount;
    out.canCrawl              = src.canCrawl;
    out.canSlide              = src.canSlide;
    out.bolt                  = toApiBolt(src.bolt);
    out.roundsPerMinute       = src.rpm;
    if (src.recoilPush) {
        out.recoilPushData = resource::GunRecoilPushData{
            src.recoilPush->groundStrength,
            src.recoilPush->airStrength,
            src.recoilPush->sneakStrength,
            src.recoilPush->crawlStrength,
            src.recoilPush->perProjectile,
            src.recoilPush->projectileMultiplier,
        };
    }

    auto& b               = out.bulletData;
    b.life                = src.bullet.life;
    b.bulletAmount        = src.bullet.bulletAmount;
    b.damage              = src.bullet.damage;
    b.speed               = src.bullet.speed;
    b.gravity             = src.bullet.gravity;
    b.knockback           = src.bullet.knockback;
    b.friction            = src.bullet.friction;
    b.pierce              = src.bullet.pierce;
    b.ignite              = {src.bullet.ignite.entity, src.bullet.ignite.block};
    b.igniteEntityTime    = src.bullet.igniteEntityTime;
    b.tracerCountInterval = src.bullet.tracerCountInterval;
    b.tracerSize          = src.bullet.tracerSize;
    if (src.bullet.extraDamage) {
        resource::ExtraDamage ed;
        ed.armorIgnore        = src.bullet.extraDamage->armorIgnore;
        ed.headShotMultiplier = src.bullet.extraDamage->headShotMultiplier;
        ed.damageAdjust.reserve(src.bullet.extraDamage->damageAdjust.size());
        for (auto const& pair : src.bullet.extraDamage->damageAdjust) {
            ed.damageAdjust.push_back({pair.distance, pair.damage});
        }
        b.extraDamage = std::move(ed);
    }
    if (src.bullet.explosion) {
        auto const& e = *src.bullet.explosion;
        b.explosion   = resource::ExplosionData{e.explode, e.radius, e.damage, e.knockback, e.destroyBlock, e.delay};
    }

    out.drawTime              = src.drawTime;
    out.putAwayTime           = src.putAwayTime;
    out.sprintTime            = src.sprintTime;
    out.aimTime               = src.aimTime;
    out.forceAimExitOnReload  = src.forceAimExitOnReload;
    out.forceAimExitOnBolt    = src.forceAimExitOnBolt;
    out.boltActionTime        = src.boltActionTime;
    out.boltFeedTime          = src.boltFeedTime;
    out.fireSound             = {src.fireSound.fireMultiplier, src.fireSound.silenceMultiplier};
    out.reloadData.type       = toApiFeedType(src.reload.type);
    out.reloadData.infinite   = src.reload.infinite;
    out.reloadData.feed       = {src.reload.feed.empty, src.reload.feed.tactical};
    out.reloadData.cooldown   = {src.reload.cooldown.empty, src.reload.cooldown.tactical};

    out.fireModeSet.reserve(src.fireModes.size());
    for (auto const& m : src.fireModes) {
        out.fireModeSet.push_back(m ? toApiFireMode(*m) : item::FireMode::UNKNOWN);
    }
    for (auto const& [mode, adj] : src.fireModeAdjust) {
        out.fireModeAdjust.emplace(
            toApiFireMode(mode),
            resource::GunFireModeAdjustData{
                adj.damage,
                adj.rpm,
                adj.speed,
                adj.knockback,
                adj.armorIgnore,
                adj.headShotMultiplier,
                adj.aimInaccuracy,
                adj.otherInaccuracy,
            }
        );
    }
    out.burstData = {src.burst.continuousShoot, src.burst.count, src.burst.bpm, src.burst.minInterval};
    out.crawlRecoilMultiplier = src.crawlRecoilMultiplier;
    auto copyRecoil = [](std::vector<pack::RecoilKeyFrame> const& in, std::vector<resource::GunRecoilKeyFrame>& dst) {
        dst.reserve(in.size());
        for (auto const& kf : in) {
            resource::GunRecoilKeyFrame outKf;
            outKf.time = kf.time;
            if (kf.value.size() >= 2) {
                outKf.value = {kf.value[0], kf.value[1]};
            } else if (kf.value.size() == 1) {
                outKf.value = {kf.value[0], kf.value[0]};
            }
            dst.push_back(outKf);
        }
    };
    copyRecoil(src.recoil.pitch, out.recoil.pitch);
    copyRecoil(src.recoil.yaw, out.recoil.yaw);
    out.hurtBobTweakMultiplier = src.hurtBobTweakMultiplier;

    out.inaccuracy = resource::defaultInaccuracyMap();
    if (src.inaccuracy) {
        for (auto const& [k, v] : *src.inaccuracy) {
            out.inaccuracy[toApiInaccuracyType(k)] = v;
        }
    }
    out.moveSpeed = {src.movementSpeed.base, src.movementSpeed.aim, src.movementSpeed.reload};
    if (src.melee) {
        out.meleeData.distance = src.melee->distance;
        out.meleeData.cooldown = src.melee->cooldown;
        if (src.melee->defaultMelee) {
            auto const& dm = *src.melee->defaultMelee;
            out.meleeData.defaultMelee = resource::GunDefaultMeleeData{
                dm.distance,
                dm.rangeAngle,
                dm.cooldown,
                dm.damage,
                dm.knockback,
                dm.prep,
                dm.animationType.value_or("melee_push"),
            };
        }
    }
    if (src.heat) {
        auto const& h = *src.heat;
        out.heatData  = resource::GunHeatData{
            h.max,
            h.perShot,
            h.coolingMultiplier,
            h.inventoryCoolingPerTick,
            static_cast<int64_t>(h.coolingDelay),
            static_cast<int64_t>(h.overHeatTime),
            h.minInaccuracy,
            h.maxInaccuracy,
            h.minRpmMod,
            h.maxRpmMod,
        };
    }
    for (auto const& slotName : src.allowAttachmentTypes) {
        if (!slotName) continue;
        auto const t = item::attachmentTypeFromName(*slotName);
        if (t != item::AttachmentType::NONE) out.allowAttachments.push_back(t);
    }
    if (src.exclusiveAttachments.is_object()) {
        for (auto const& [k, v] : src.exclusiveAttachments.items()) {
            if (!v.is_object()) continue;
            if (auto id = ResourceLocation::parse(k)) {
                out.exclusiveAttachments.emplace(std::move(*id), attachmentDataFromExclusiveJson(v));
            }
        }
    }
    out.weight = src.weight;
    for (size_t i = 0; i < src.builtInAttachments.size() && i < 6; ++i) {
        if (!src.builtInAttachments[i]) continue;
        auto const& spec = *src.builtInAttachments[i];
        resource::BuiltInAttachment bi;
        bi.attachments.reserve(spec.attachments.size());
        for (auto const& a : spec.attachments) bi.attachments.push_back(toApiId(a));
        if (spec.defaultAttachment) bi.defaultAttachment = toApiId(*spec.defaultAttachment);
        if (spec.displayAttachment) bi.displayAttachment = toApiId(*spec.displayAttachment);
        bi.showIcon = spec.showIcon;
        auto const slotType = item::attachmentTypeFromName(gun::AttachmentTypes[i].serialized);
        if (slotType != item::AttachmentType::NONE) {
            out.builtInAttachments.emplace(slotType, std::move(bi));
        }
    }
    if (src.script) out.script = toApiId(*src.script);
    out.allowAmmoUnload = src.allowAmmoUnload;
    for (auto const& [mode, cd] : src.charging) {
        out.chargeData.emplace(
            toApiFireMode(mode),
            resource::ChargeData{
                toApiChargeType(cd.type),
                cd.increasePerTick,
                cd.decreasePerTick,
                cd.decreaseOnFire,
                cd.maxCharge,
                cd.fireThreshold,
                cd.chargeDuringCooldown,
            }
        );
    }
    return out;
}

} // namespace tacz::api::internal
