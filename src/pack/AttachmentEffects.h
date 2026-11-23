#pragma once
#include "gun/AttachmentEffects.h"
#include "gun/GunStats.h"
#include "gun/InstalledAttachments.h"
#include "gun/Melee.h"
#include "gun/ShootRules.h"
#include "pack/GunPackLoader.h"

namespace tacz::pack {
inline AttachmentDisplay const* installedScope(GunPackRegistry const& packs,gun::InstalledAttachments const& installed) {
    auto id=ResourceId::parse(installed[0]);
    auto entry=id ? packs.attachment(*id) : nullptr;
    return entry && (entry->index.type=="scope" || entry->index.type=="SCOPE") && entry->index.display
        ? packs.attachmentDisplay(*entry->index.display) : nullptr;
}
inline nlohmann::json const* attachmentEffectData(GunPackRegistry const& packs,GunData const& gun,
    gun::InstalledAttachments const& installed,size_t slot) {
    auto id=ResourceId::parse(installed[slot]);
    auto entry=id ? packs.attachment(*id) : nullptr;
    if (!entry || (entry->index.type!=gun::AttachmentTypes[slot].serialized
        && entry->index.type!=gun::AttachmentTypes[slot].constant)) return nullptr;
    if (gun.exclusiveAttachments.is_object()) {
        auto it=gun.exclusiveAttachments.find(id->toString());
        if (it!=gun.exclusiveAttachments.end() && it->is_object()) return &*it;
    }
    return &entry->data.raw;
}
inline int attachmentMagLevel(GunPackRegistry const& packs,GunData const& data,gun::InstalledAttachments const& installed) {
    auto raw=attachmentEffectData(packs,data,installed,5);
    if (!raw) return 0;
    auto it=raw->find("extended_mag_level");
    return it!=raw->end() && it->is_number_integer() ? gun::extendedMagLevel(it->get<int>()) : 0;
}
inline std::vector<gun::StaticModifier> attachmentModifiers(GunPackRegistry const& packs,GunData const& data,
    gun::InstalledAttachments const& installed,std::string_view key,std::string_view legacy={}) {
    std::vector<gun::StaticModifier> result;
    for (size_t i=0;i<installed.size();++i) if (!installed[i].empty())
        if (auto raw=attachmentEffectData(packs,data,installed,i)) {
            result.push_back(gun::propertyModifier(*raw,key,legacy));
        }
    return result;
}
inline double attachmentProperty(GunPackRegistry const& packs,GunData const& data,gun::InstalledAttachments const& installed,
    double base,std::string_view key,std::string_view legacy={}) {
    return gun::evaluateModifiers(base,attachmentModifiers(packs,data,installed,key,legacy));
}
inline std::vector<gun::StaticModifier> attachmentRecoil(GunPackRegistry const& packs,GunData const& data,
    gun::InstalledAttachments const& installed,std::string_view axis) {
    std::vector<gun::StaticModifier> result;
    for (size_t i=0;i<installed.size();++i) if (!installed[i].empty())
        if (auto raw=attachmentEffectData(packs,data,installed,i)) {
            auto modern=gun::effectField(*raw,"recoil");
            gun::StaticModifier modifier;
            if (modern && !modern->is_null()) modifier=gun::staticModifier(gun::effectField(*modern,axis));
            else if (auto legacy=gun::effectField(*raw,"recoil_modifier"))
                modifier.percent=gun::effectNumber(gun::effectField(*legacy,axis),0);
            result.push_back(modifier);
        }
    return result;
}
// RpmModifier cache: the gun's rpm for the mode with the installed modifiers applied, rounded like Java's
// (int) Math.round. GunData.getShootInterval clamps it to 1..1200 afterwards.
inline int attachmentRpm(GunPackRegistry const& packs,GunData const& data,gun::InstalledAttachments const& installed,
    std::optional<FireMode> mode) {
    return gun::roundToInt(attachmentProperty(packs,data,installed,gun::roundsPerMinute(data,mode),"rpm"));
}
// What a bullet takes from the gun when it is fired (EntityKineticBullet's constructor reading the
// AttachmentCacheProperty, and ModernKineticGunScriptAPI.shootOnce for the speed).
struct AttachmentShot {
    double speedPerTick=0;
    gun::BulletDamage damage;
    int pierce=1;
    float knockback=0;
};
inline AttachmentShot attachmentShot(GunPackRegistry const& packs,GunData const& data,gun::InstalledAttachments const& installed,
    std::optional<FireMode> mode,gun::DamageConfig const& config={}) {
    auto eval=[&](double base,std::string_view key) { return static_cast<float>(attachmentProperty(packs,data,installed,base,key)); };
    auto const* adjust=data.fireModeAdjustFor(mode);
    auto const& extra=data.bullet.extraDamage;
    AttachmentShot shot;
    shot.damage=gun::BulletDamage::from(data,mode,config);
    // DamageModifier.eval: every distance/damage pair is evaluated on its own.
    for (auto& pair:shot.damage.table) pair.damage=eval(pair.damage,"damage");
    shot.damage.effectiveRange=eval(gun::effectiveRange(data),"effective_range");
    // The cache keeps the raw sums; the clamps come after the modifiers.
    float headShot=((extra ? extra->headShotMultiplier : 0.f)+(adjust ? adjust->headShotMultiplier : 0.f))*config.headShotBase;
    shot.damage.headShot=std::max(eval(headShot,"head_shot"),0.f);
    float armorIgnore=((extra ? extra->armorIgnore : 0.f)+(adjust ? adjust->armorIgnore : 0.f))*config.armorIgnoreBase;
    shot.damage.armorIgnore=std::clamp(eval(armorIgnore,"armor_ignore"),0.f,1.f);
    shot.speedPerTick=gun::bulletSpeedPerTick(eval(data.bullet.speed+(adjust ? adjust->speed : 0.f),"ammo_speed"));
    shot.pierce=std::max(gun::roundToInt(attachmentProperty(packs,data,installed,data.bullet.pierce,"pierce")),1);
    shot.knockback=std::max(eval(data.bullet.knockback+(adjust ? adjust->knockback : 0.f),"knockback"),0.f);
    return shot;
}
// ExtraMovementModifier cache (MoveSpeed.of): the gun's movement_speed plus every installed attachment's
// movement_speed fields, each clamped to 0 or more.
inline MoveSpeed attachmentMoveSpeed(GunPackRegistry const& packs,GunData const& data,gun::InstalledAttachments const& installed) {
    MoveSpeed result=data.movementSpeed;
    bool any=false;
    for (size_t i=0;i<installed.size();++i) if (!installed[i].empty())
        if (auto raw=attachmentEffectData(packs,data,installed,i))
            if (auto speed=gun::effectField(*raw,"movement_speed"); speed && speed->is_object()) {
                any=true;
                result.base+=static_cast<float>(gun::effectNumber(gun::effectField(*speed,"base"),0));
                result.aim+=static_cast<float>(gun::effectNumber(gun::effectField(*speed,"aim"),0));
                result.reload+=static_cast<float>(gun::effectNumber(gun::effectField(*speed,"reload"),0));
            }
    // Java only calls MoveSpeed.of (with its 0 floor) when some installed attachment has the modifier.
    if (any) { result.base=std::max(0.f,result.base); result.aim=std::max(0.f,result.aim); result.reload=std::max(0.f,result.reload); }
    return result;
}
// WeightModifier cache: the gun's weight with the installed modifiers (and the deprecated `weight` addend).
inline float attachmentWeight(GunPackRegistry const& packs,GunData const& data,gun::InstalledAttachments const& installed) {
    return static_cast<float>(attachmentProperty(packs,data,installed,data.weight,"weight_modifier","weight"));
}
inline float attachmentFlashScale(GunPackRegistry const& packs,GunData const& data,gun::InstalledAttachments const& installed) {
    return gun::muzzleFlashScale(attachmentEffectData(packs,data,installed,1));
}
inline bool attachmentUseSilenceSound(GunPackRegistry const& packs,GunData const& data,gun::InstalledAttachments const& installed) {
    for (size_t i=0;i<installed.size();++i) if (!installed[i].empty())
        if (gun::useSilenceSound(attachmentEffectData(packs,data,installed,i))) return true;
    return false;
}
inline AttachmentMeleeData const* attachmentMeleeData(GunPackRegistry const& packs,gun::InstalledAttachments const& installed,size_t slot) {
    if (slot>=installed.size() || installed[slot].empty()) return nullptr;
    auto id=ResourceId::parse(installed[slot]);
    auto entry=id ? packs.attachment(*id) : nullptr;
    if (!entry || (entry->index.type!=gun::AttachmentTypes[slot].serialized
        && entry->index.type!=gun::AttachmentTypes[slot].constant)) return nullptr;
    return entry->data.melee ? &*entry->data.melee : nullptr;
}
inline std::optional<gun::melee::Action> resolveGunMelee(GunPackRegistry const& packs,GunData const& data,
    gun::InstalledAttachments const& installed) {
    return gun::melee::resolve(data.melee,attachmentMeleeData(packs,installed,1),attachmentMeleeData(packs,installed,2));
}
inline float attachmentInaccuracy(GunPackRegistry const& packs,GunData const& data,gun::InstalledAttachments const& installed,
    InaccuracyType type,float base) {
    auto key=type==InaccuracyType::Aim ? "aim_inaccuracy" : type==InaccuracyType::Sneak ? "sneak_inaccuracy"
        : type==InaccuracyType::Lie ? "lie_inaccuracy" : "inaccuracy";
    auto legacy=type==InaccuracyType::Aim || type==InaccuracyType::Sneak || type==InaccuracyType::Lie ? "" : "inaccuracy_addend";
    return static_cast<float>(attachmentProperty(packs,data,installed,base,key,legacy));
}
} // namespace tacz::pack
