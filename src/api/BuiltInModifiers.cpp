#include "api/BuiltInModifiers.h"

#include <algorithm>
#include <atomic>
#include <climits>
#include <cmath>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <nlohmann/json.hpp>

#include "gun/AttachmentEffects.h"
#include "model/GunDiagram.h"
#include "tacz/api/GunProperties.h"
#include "tacz/api/modifier/AttachmentPropertyManager.h"

namespace tacz::api::modifier::internal {
namespace {

namespace gd = ::tacz::model::gundiagram;

std::atomic<item::FireMode (*)(ItemStackBase const&)>               gReadFireMode{nullptr};
std::atomic<BuiltInEvalConfig (*)(std::optional<LogicalSide>)>      gReadConfig{nullptr};
thread_local std::optional<LogicalSide>                             tSideOverride;
thread_local std::optional<item::FireMode>                          tFireModeOverride;

item::FireMode currentFireMode(ItemStackBase const& gunItem) {
    if (tFireModeOverride) return *tFireModeOverride;
    if (auto fn = gReadFireMode.load(std::memory_order_acquire)) return fn(gunItem);
    return item::FireMode::UNKNOWN;
}

BuiltInEvalConfig currentConfig() {
    if (auto fn = gReadConfig.load(std::memory_order_acquire)) return fn(tSideOverride);
    return BuiltInEvalConfig{};
}

std::optional<nlohmann::json> parseObject(std::string_view json) {
    auto parsed = nlohmann::json::parse(json.begin(), json.end(), nullptr, false);
    if (parsed.is_discarded() || !parsed.is_object()) return std::nullopt;
    return parsed;
}

Modifier toApiModifier(nlohmann::json const* field) {
    auto const s = gun::staticModifier(field);
    return Modifier{s.addend, s.percent, s.multiplier, s.function};
}

std::shared_ptr<JsonProperty<Modifier>> readModifierField(
    std::string_view json, char const* key, char const* legacyAddend = nullptr
) {
    auto obj = parseObject(json);
    if (!obj) return nullptr;
    if (auto const* modern = gun::effectField(*obj, key); modern && !modern->is_null()) {
        return std::make_shared<JsonProperty<Modifier>>(toApiModifier(modern));
    }
    if (legacyAddend) {
        if (auto const* legacy = gun::effectField(*obj, legacyAddend); legacy && !legacy->is_null()) {
            Modifier m;
            m.addend = gun::effectNumber(legacy, 0.0);
            return std::make_shared<JsonProperty<Modifier>>(std::move(m));
        }
    }
    return nullptr;
}

DiagramsData makeDiagramRow(
    char const*        suffix,
    double             defaultPercent,
    double             modifierPercent,
    double             modifier,
    std::string const& value,
    std::string const& delta,
    bool               positivelyBetter
) {
    DiagramsData d;
    d.defaultPercent   = defaultPercent;
    d.modifierPercent  = modifierPercent;
    d.modifier         = modifier;
    d.titleKey         = std::string(gd::KeyPrefix) + suffix;
    d.positivelyBetter = positivelyBetter;
    d.defaultString    = value;
    d.positivelyString = value + " " + (positivelyBetter ? gd::GreenCode : gd::RedCode) + "(+" + delta + ")";
    d.negativeString   = value + " " + (positivelyBetter ? gd::RedCode : gd::GreenCode) + "(" + delta + ")";
    return d;
}

float maxRecoilKeyFrame(std::vector<resource::GunRecoilKeyFrame> const& frames) {
    if (frames.empty()) return 0.0f;
    return std::max(std::fabs(frames.front().value[0]), std::fabs(frames.front().value[1]));
}

// 1. AdsModifier ("ads", optional "ads_addend")
class AdsModifier final : public IAttachmentModifier<Modifier, float> {
public:
    std::string getId() const override { return std::string(GunProperties::ADS_TIME.name); }
    std::string getOptionalFields() const override { return "ads_addend"; }

    std::shared_ptr<JsonProperty<Modifier>> readJson(std::string_view json) const override {
        return readModifierField(json, "ads", "ads_addend");
    }

    CacheValue<float> initCache(ItemStackBase const&, resource::GunData const& gunData) const override {
        return CacheValue<float>{gunData.aimTime};
    }

    void eval(std::vector<Modifier> const& modifiers, CacheValue<float>& cache) const override {
        cache.setValue(static_cast<float>(AttachmentPropertyManager::eval(modifiers, cache.getValue())));
    }

    int getDiagramsDataSize() const override { return 1; }

    std::vector<DiagramsData> getPropertyDiagramsData(
        ItemStackBase const&, resource::GunData const& gunData, AttachmentCacheProperty const& cacheProperty
    ) const override {
        float const base     = gunData.aimTime;
        float const modified = cacheProperty.getCache(GunProperties::ADS_TIME);
        float const diff     = modified - base;
        return {makeDiagramRow(
            "ads",
            std::min(base / 0.5, 1.0),
            std::min(diff / 0.5, 1.0),
            diff,
            gd::fixed(modified, 2) + "s",
            gd::fixed(diff, 2),
            false
        )};
    }
};

// 2. AmmoSpeedModifier ("ammo_speed")
class AmmoSpeedModifier final : public IAttachmentModifier<Modifier, float> {
public:
    std::string getId() const override { return std::string(GunProperties::AMMO_SPEED.name); }

    std::shared_ptr<JsonProperty<Modifier>> readJson(std::string_view json) const override {
        return readModifierField(json, "ammo_speed");
    }

    CacheValue<float> initCache(ItemStackBase const& gunItem, resource::GunData const& gunData) const override {
        auto const* adj = gunData.getFireModeAdjustData(currentFireMode(gunItem));
        return CacheValue<float>{gunData.bulletData.speed + (adj ? adj->speed : 0.0f)};
    }

    void eval(std::vector<Modifier> const& modifiers, CacheValue<float>& cache) const override {
        cache.setValue(static_cast<float>(AttachmentPropertyManager::eval(modifiers, cache.getValue())));
    }

    int getDiagramsDataSize() const override { return 1; }

    std::vector<DiagramsData> getPropertyDiagramsData(
        ItemStackBase const& gunItem, resource::GunData const& gunData, AttachmentCacheProperty const& cacheProperty
    ) const override {
        auto const* adj      = gunData.getFireModeAdjustData(currentFireMode(gunItem));
        float const rawBase  = gunData.bulletData.speed + (adj ? adj->speed : 0.0f);
        float const rawMod   = cacheProperty.getCache(GunProperties::AMMO_SPEED);
        float const g        = currentConfig().globalBulletSpeedModifier;
        float const base     = rawBase * g;
        float const modified = rawMod * g;
        float const diff     = (rawMod - rawBase) * g;
        float const maxSpeed = 600.0f * g;
        return {makeDiagramRow(
            "ammo_speed",
            std::min(base / maxSpeed, 1.0f),
            std::min(diff / maxSpeed, 1.0f),
            diff,
            gd::whole(gd::javaRound(modified)) + "m/s",
            gd::whole(gd::javaRound(diff)),
            true
        )};
    }
};

// 3. ArmorIgnoreModifier ("armor_ignore")
class ArmorIgnoreModifier final : public IAttachmentModifier<Modifier, float> {
public:
    std::string getId() const override { return std::string(GunProperties::ARMOR_IGNORE.name); }

    std::shared_ptr<JsonProperty<Modifier>> readJson(std::string_view json) const override {
        return readModifierField(json, "armor_ignore");
    }

    CacheValue<float> initCache(ItemStackBase const& gunItem, resource::GunData const& gunData) const override {
        auto const* adj   = gunData.getFireModeAdjustData(currentFireMode(gunItem));
        auto const& extra = gunData.bulletData.extraDamage;
        float       base  = extra ? extra->armorIgnore : 0.0f;
        if (adj) base += adj->armorIgnore;
        base *= currentConfig().armorIgnoreBaseMultiplier;
        return CacheValue<float>{base};
    }

    void eval(std::vector<Modifier> const& modifiers, CacheValue<float>& cache) const override {
        cache.setValue(static_cast<float>(AttachmentPropertyManager::eval(modifiers, cache.getValue())));
    }

    int getDiagramsDataSize() const override { return 1; }

    std::vector<DiagramsData> getPropertyDiagramsData(
        ItemStackBase const& gunItem, resource::GunData const& gunData, AttachmentCacheProperty const& cacheProperty
    ) const override {
        auto const* adj      = gunData.getFireModeAdjustData(currentFireMode(gunItem));
        auto const& extra    = gunData.bulletData.extraDamage;
        float       base     = extra ? extra->armorIgnore : 0.0f;
        if (adj) base += adj->armorIgnore;
        base *= currentConfig().armorIgnoreBaseMultiplier;
        float const modified = cacheProperty.getCache(GunProperties::ARMOR_IGNORE);
        float const diff     = modified - base;
        return {makeDiagramRow(
            "armor_ignore",
            gd::clamp01(base),
            gd::clamp01(diff),
            diff,
            gd::fixed(modified * 100.0, 1) + "%",
            gd::fixed(diff * 100.0, 1) + "%",
            true
        )};
    }
};

// 4. DamageModifier ("damage")
class DamageModifier final : public IAttachmentModifier<Modifier, std::vector<DistanceDamagePair>> {
public:
    std::string getId() const override { return std::string(GunProperties::DAMAGE.name); }

    std::shared_ptr<JsonProperty<Modifier>> readJson(std::string_view json) const override {
        return readModifierField(json, "damage");
    }

    CacheValue<std::vector<DistanceDamagePair>> initCache(
        ItemStackBase const& gunItem, resource::GunData const& gunData
    ) const override {
        auto const* adj   = gunData.getFireModeAdjustData(currentFireMode(gunItem));
        float const fAdj  = adj ? adj->damageAmount : 0.0f;
        float const mult  = currentConfig().damageBaseMultiplier;
        auto const& extra = gunData.bulletData.extraDamage;
        std::vector<DistanceDamagePair> table;
        if (extra) {
            table.reserve(extra->damageAdjust.size());
            for (auto const& pair : extra->damageAdjust) {
                table.push_back({pair.distance, (pair.damage + fAdj) * mult});
            }
        } else {
            table.push_back({static_cast<float>(INT_MAX), (gunData.bulletData.damage + fAdj) * mult});
        }
        return CacheValue<std::vector<DistanceDamagePair>>{std::move(table)};
    }

    void eval(std::vector<Modifier> const& modifiers, CacheValue<std::vector<DistanceDamagePair>>& cache) const override {
        std::vector<DistanceDamagePair> out;
        out.reserve(cache.getValue().size());
        for (auto const& pair : cache.getValue()) {
            out.push_back({pair.distance, static_cast<float>(AttachmentPropertyManager::eval(modifiers, pair.damage))});
        }
        cache.setValue(std::move(out));
    }

    int getDiagramsDataSize() const override { return 1; }

    std::vector<DiagramsData> getPropertyDiagramsData(
        ItemStackBase const& gunItem, resource::GunData const& gunData, AttachmentCacheProperty const& cacheProperty
    ) const override {
        auto const* adj   = gunData.getFireModeAdjustData(currentFireMode(gunItem));
        float const fAdj  = adj ? adj->damageAmount : 0.0f;
        auto const& extra = gunData.bulletData.extraDamage;
        float const raw   = (extra && !extra->damageAdjust.empty())
                              ? extra->damageAdjust.front().damage
                              : gunData.bulletData.damage;
        float const base  = (raw + fAdj) * currentConfig().damageBaseMultiplier;
        auto const& tbl   = cacheProperty.getCache(GunProperties::DAMAGE);
        float const mod   = tbl.empty() ? 0.0f : tbl.front().damage;
        float const diff  = mod - base;
        return {makeDiagramRow(
            "damage",
            std::min(base / 50.0, 1.0),
            std::min(diff / 50.0, 1.0),
            diff,
            gd::fixed(mod, 2),
            gd::fixed(diff, 2),
            true
        )};
    }
};

// 5. EffectiveRangeModifier ("effective_range")
class EffectiveRangeModifier final : public IAttachmentModifier<Modifier, float> {
public:
    std::string getId() const override { return std::string(GunProperties::EFFECTIVE_RANGE.name); }

    std::shared_ptr<JsonProperty<Modifier>> readJson(std::string_view json) const override {
        return readModifierField(json, "effective_range");
    }

    CacheValue<float> initCache(ItemStackBase const&, resource::GunData const& gunData) const override {
        auto const& extra = gunData.bulletData.extraDamage;
        float const range = (extra && !extra->damageAdjust.empty())
                              ? extra->damageAdjust.front().distance
                              : static_cast<float>(INT_MAX);
        return CacheValue<float>{range};
    }

    void eval(std::vector<Modifier> const& modifiers, CacheValue<float>& cache) const override {
        cache.setValue(static_cast<float>(AttachmentPropertyManager::eval(modifiers, cache.getValue())));
    }

    int getDiagramsDataSize() const override { return 1; }

    std::vector<DiagramsData> getPropertyDiagramsData(
        ItemStackBase const&, resource::GunData const& gunData, AttachmentCacheProperty const& cacheProperty
    ) const override {
        auto const& extra = gunData.bulletData.extraDamage;
        float       base  = (extra && !extra->damageAdjust.empty()) ? extra->damageAdjust.front().distance : 0.0f;
        float       mod   = cacheProperty.getCache(GunProperties::EFFECTIVE_RANGE);
        base              = std::min(base, 1024.0f);
        mod               = std::min(mod, 1024.0f);
        float const diff  = mod - base;
        return {makeDiagramRow(
            "effective_range",
            std::min(base / 100.0, 1.0),
            std::min(diff / 100.0, 1.0),
            diff,
            gd::fixed(mod, 1) + "m",
            gd::fixed(diff, 1),
            true
        )};
    }
};

// 6. ExplosionModifier ("explosion")
struct ExplosionModifierValue {
    bool     explode      = false;
    Modifier radius;
    Modifier damage;
    bool     knockback    = false;
    bool     destroyBlock = false;
    Modifier delay;
};

class ExplosionModifier final : public IAttachmentModifier<ExplosionModifierValue, ExplosionData> {
public:
    std::string getId() const override { return std::string(GunProperties::EXPLOSION.name); }

    std::shared_ptr<JsonProperty<ExplosionModifierValue>> readJson(std::string_view json) const override {
        auto obj = parseObject(json);
        if (!obj) return nullptr;
        auto const* exp = gun::effectField(*obj, "explosion");
        if (!exp || !exp->is_object()) return nullptr;
        ExplosionModifierValue v;
        if (auto const* f = gun::effectField(*exp, "explode"); f && f->is_boolean()) v.explode = f->get<bool>();
        if (auto const* f = gun::effectField(*exp, "knockback"); f && f->is_boolean()) v.knockback = f->get<bool>();
        if (auto const* f = gun::effectField(*exp, "destroy_block"); f && f->is_boolean()) v.destroyBlock = f->get<bool>();
        if (auto const* f = gun::effectField(*exp, "radius"); f && !f->is_null()) v.radius = toApiModifier(f);
        if (auto const* f = gun::effectField(*exp, "damage"); f && !f->is_null()) v.damage = toApiModifier(f);
        if (auto const* f = gun::effectField(*exp, "delay"); f && !f->is_null()) v.delay = toApiModifier(f);
        return std::make_shared<JsonProperty<ExplosionModifierValue>>(std::move(v));
    }

    CacheValue<ExplosionData> initCache(ItemStackBase const&, resource::GunData const& gunData) const override {
        return CacheValue<ExplosionData>{
            gunData.bulletData.explosion.value_or(ExplosionData{false, 0.5f, 2.0f, false, false, 30.0f})
        };
    }

    void eval(std::vector<ExplosionModifierValue> const& modifiedValues, CacheValue<ExplosionData>& cache) const override {
        auto const& cur = cache.getValue();
        std::vector<bool>     explodeVals{cur.explode};
        std::vector<bool>     knockVals{cur.knockback};
        std::vector<bool>     destroyVals{cur.destroyBlock};
        std::vector<Modifier> radiusMods, damageMods, delayMods;
        for (auto const& v : modifiedValues) {
            explodeVals.push_back(v.explode);
            knockVals.push_back(v.knockback);
            destroyVals.push_back(v.destroyBlock);
            radiusMods.push_back(v.radius);
            damageMods.push_back(v.damage);
            delayMods.push_back(v.delay);
        }
        bool const explode = cur.explode || AttachmentPropertyManager::eval(explodeVals, false);
        if (!explode) return;
        ExplosionData next;
        next.explode      = true;
        next.radius       = static_cast<float>(AttachmentPropertyManager::eval(radiusMods, cur.radius));
        next.damage       = static_cast<float>(AttachmentPropertyManager::eval(damageMods, cur.damage));
        next.knockback    = AttachmentPropertyManager::eval(knockVals, false);
        next.destroyBlock = AttachmentPropertyManager::eval(destroyVals, false);
        next.delay        = static_cast<float>(AttachmentPropertyManager::eval(delayMods, cur.delay));
        cache.setValue(std::move(next));
    }
};

// 7. HeadShotModifier ("head_shot")
class HeadShotModifier final : public IAttachmentModifier<Modifier, float> {
public:
    std::string getId() const override { return std::string(GunProperties::HEADSHOT_MULTIPLIER.name); }

    std::shared_ptr<JsonProperty<Modifier>> readJson(std::string_view json) const override {
        return readModifierField(json, "head_shot");
    }

    CacheValue<float> initCache(ItemStackBase const& gunItem, resource::GunData const& gunData) const override {
        auto const* adj   = gunData.getFireModeAdjustData(currentFireMode(gunItem));
        auto const& extra = gunData.bulletData.extraDamage;
        float       base  = extra ? extra->headShotMultiplier : 0.0f;
        if (adj) base += adj->headShotMultiplier;
        base *= currentConfig().headShotBaseMultiplier;
        return CacheValue<float>{base};
    }

    void eval(std::vector<Modifier> const& modifiers, CacheValue<float>& cache) const override {
        cache.setValue(static_cast<float>(AttachmentPropertyManager::eval(modifiers, cache.getValue())));
    }

    int getDiagramsDataSize() const override { return 1; }

    std::vector<DiagramsData> getPropertyDiagramsData(
        ItemStackBase const& gunItem, resource::GunData const& gunData, AttachmentCacheProperty const& cacheProperty
    ) const override {
        auto const* adj   = gunData.getFireModeAdjustData(currentFireMode(gunItem));
        auto const& extra = gunData.bulletData.extraDamage;
        float       base  = extra ? extra->headShotMultiplier : 0.0f;
        if (adj) base += adj->headShotMultiplier;
        base *= currentConfig().headShotBaseMultiplier;
        float const mod   = cacheProperty.getCache(GunProperties::HEADSHOT_MULTIPLIER);
        float const diff  = mod - base;
        return {makeDiagramRow(
            "head_shot",
            gd::clamp01(base / 5.0),
            gd::clamp01(diff / 5.0),
            diff,
            "x" + gd::fixed(mod, 2),
            gd::fixed(diff, 2),
            true
        )};
    }
};

// 8. IgniteModifier ("ignite")
class IgniteModifier final : public IAttachmentModifier<Ignite, Ignite> {
public:
    std::string getId() const override { return std::string(GunProperties::IGNITE.name); }

    std::shared_ptr<JsonProperty<Ignite>> readJson(std::string_view json) const override {
        auto obj = parseObject(json);
        if (!obj) return nullptr;
        auto const* ig = gun::effectField(*obj, "ignite");
        if (!ig || ig->is_null()) return nullptr;
        Ignite out;
        if (ig->is_boolean()) {
            out.igniteEntity = ig->get<bool>();
            out.igniteBlock  = out.igniteEntity;
        } else if (ig->is_object()) {
            if (auto const* e = gun::effectField(*ig, "entity"); e && e->is_boolean()) out.igniteEntity = e->get<bool>();
            if (auto const* b = gun::effectField(*ig, "block"); b && b->is_boolean()) out.igniteBlock = b->get<bool>();
        } else {
            return nullptr;
        }
        return std::make_shared<JsonProperty<Ignite>>(out);
    }

    CacheValue<Ignite> initCache(ItemStackBase const&, resource::GunData const& gunData) const override {
        return CacheValue<Ignite>{gunData.bulletData.ignite};
    }

    void eval(std::vector<Ignite> const& modifiedValues, CacheValue<Ignite>& cache) const override {
        std::vector<bool> entityVals{cache.getValue().igniteEntity};
        std::vector<bool> blockVals{cache.getValue().igniteBlock};
        for (auto const& v : modifiedValues) {
            entityVals.push_back(v.igniteEntity);
            blockVals.push_back(v.igniteBlock);
        }
        cache.setValue(Ignite{
            AttachmentPropertyManager::eval(entityVals, false),
            AttachmentPropertyManager::eval(blockVals, false),
        });
    }
};

// 9. InaccuracyModifier ("inaccuracy", optional {"inaccuracy_addend", "aim_inaccuracy", "sneak_inaccuracy", "lie_inaccuracy"})
class InaccuracyModifier final
    : public IAttachmentModifier<std::map<InaccuracyType, Modifier>, std::map<InaccuracyType, float>> {
public:
    std::string getId() const override { return std::string(GunProperties::INACCURACY.name); }
    std::string getOptionalFields() const override { return "inaccuracy_addend"; }
    std::vector<std::string> getOptionalFieldList() const override {
        return {"inaccuracy_addend", "aim_inaccuracy", "sneak_inaccuracy", "lie_inaccuracy"};
    }

    std::shared_ptr<JsonProperty<std::map<InaccuracyType, Modifier>>> readJson(std::string_view json) const override {
        auto obj = parseObject(json);
        if (!obj) return nullptr;
        Modifier base;
        if (auto const* modern = gun::effectField(*obj, "inaccuracy"); modern && !modern->is_null()) {
            base = toApiModifier(modern);
        } else if (auto const* legacy = gun::effectField(*obj, "inaccuracy_addend"); legacy && !legacy->is_null()) {
            base.addend = gun::effectNumber(legacy, 0.0);
        }
        std::map<InaccuracyType, Modifier> props;
        props[InaccuracyType::STAND] = base;
        props[InaccuracyType::MOVE]  = base;
        if (auto const* aim = gun::effectField(*obj, "aim_inaccuracy"); aim && !aim->is_null()) {
            props[InaccuracyType::AIM] = toApiModifier(aim);
        }
        if (auto const* sneak = gun::effectField(*obj, "sneak_inaccuracy"); sneak && !sneak->is_null()) {
            props[InaccuracyType::SNEAK] = toApiModifier(sneak);
        }
        if (auto const* lie = gun::effectField(*obj, "lie_inaccuracy"); lie && !lie->is_null()) {
            props[InaccuracyType::LIE] = toApiModifier(lie);
        }
        return std::make_shared<JsonProperty<std::map<InaccuracyType, Modifier>>>(std::move(props));
    }

    CacheValue<std::map<InaccuracyType, float>> initCache(
        ItemStackBase const& gunItem, resource::GunData const& gunData
    ) const override {
        auto const* adj = gunData.getFireModeAdjustData(currentFireMode(gunItem));
        std::map<InaccuracyType, float> out;
        for (auto type : {InaccuracyType::STAND, InaccuracyType::MOVE, InaccuracyType::SNEAK, InaccuracyType::LIE, InaccuracyType::AIM}) {
            float const addend = adj ? (type == InaccuracyType::AIM ? adj->aimInaccuracy : adj->otherInaccuracy) : 0.0f;
            out[type] = gunData.getInaccuracy(type, addend);
        }
        return CacheValue<std::map<InaccuracyType, float>>{std::move(out)};
    }

    void eval(
        std::vector<std::map<InaccuracyType, Modifier>> const& modifiedValues,
        CacheValue<std::map<InaccuracyType, float>>&           cache
    ) const override {
        std::map<InaccuracyType, float> result;
        for (auto const& [type, baseVal] : cache.getValue()) {
            std::vector<Modifier> list;
            for (auto const& m : modifiedValues) {
                if (auto it = m.find(type); it != m.end()) list.push_back(it->second);
            }
            result[type] = static_cast<float>(AttachmentPropertyManager::eval(list, baseVal));
        }
        cache.setValue(std::move(result));
    }

    int getDiagramsDataSize() const override { return 4; }

    std::vector<DiagramsData> getPropertyDiagramsData(
        ItemStackBase const& gunItem, resource::GunData const& gunData, AttachmentCacheProperty const& cacheProperty
    ) const override {
        auto const* adj   = gunData.getFireModeAdjustData(currentFireMode(gunItem));
        auto const& table = cacheProperty.getCache(GunProperties::INACCURACY);
        auto getCached = [&](InaccuracyType t, float fallback) {
            auto it = table.find(t);
            return it == table.end() ? fallback : it->second;
        };
        auto buildNormal = [&](InaccuracyType type, char const* suffix) {
            float const base = gunData.getInaccuracy(type, adj ? adj->otherInaccuracy : 0.0f);
            float const mod  = getCached(type, base);
            float const diff = mod - base;
            return makeDiagramRow(
                suffix,
                std::min(base / 10.0, 1.0),
                std::min(diff / 10.0, 1.0),
                diff,
                gd::fixed(mod, 2),
                gd::fixed(diff, 2),
                false
            );
        };
        float const rawAimBase = gunData.getInaccuracy(InaccuracyType::AIM, adj ? adj->aimInaccuracy : 0.0f);
        float const rawAimMod  = getCached(InaccuracyType::AIM, rawAimBase);
        float const aimBase    = std::clamp(1.0f - rawAimBase, 0.0f, 1.0f);
        float const aimMod     = std::clamp(1.0f - rawAimMod, 0.0f, 1.0f);
        float const aimDiff    = aimMod - aimBase;
        return {
            buildNormal(InaccuracyType::STAND, "hipfire_inaccuracy"),
            buildNormal(InaccuracyType::SNEAK, "sneak_inaccuracy"),
            buildNormal(InaccuracyType::LIE, "lie_inaccuracy"),
            makeDiagramRow(
                "aim_inaccuracy",
                gd::clamp01(aimBase),
                gd::clamp01(aimDiff),
                aimDiff,
                gd::fixed(aimMod * 100.0, 1) + "%",
                gd::fixed(aimDiff * 100.0, 1) + "%",
                true
            ),
        };
    }
};

// 10. KnockbackModifier ("knockback")
class KnockbackModifier final : public IAttachmentModifier<Modifier, float> {
public:
    std::string getId() const override { return std::string(GunProperties::KNOCKBACK.name); }

    std::shared_ptr<JsonProperty<Modifier>> readJson(std::string_view json) const override {
        return readModifierField(json, "knockback");
    }

    CacheValue<float> initCache(ItemStackBase const& gunItem, resource::GunData const& gunData) const override {
        auto const* adj = gunData.getFireModeAdjustData(currentFireMode(gunItem));
        return CacheValue<float>{gunData.bulletData.knockback + (adj ? adj->knockback : 0.0f)};
    }

    void eval(std::vector<Modifier> const& modifiers, CacheValue<float>& cache) const override {
        cache.setValue(static_cast<float>(AttachmentPropertyManager::eval(modifiers, cache.getValue())));
    }

    int getDiagramsDataSize() const override { return 1; }

    std::vector<DiagramsData> getPropertyDiagramsData(
        ItemStackBase const& gunItem, resource::GunData const& gunData, AttachmentCacheProperty const& cacheProperty
    ) const override {
        auto const* adj  = gunData.getFireModeAdjustData(currentFireMode(gunItem));
        float const base = gunData.bulletData.knockback + (adj ? adj->knockback : 0.0f);
        float const mod  = cacheProperty.getCache(GunProperties::KNOCKBACK);
        float const diff = mod - base;
        return {makeDiagramRow(
            "knockback",
            gd::clamp01(base),
            gd::clamp01(diff),
            diff,
            gd::fixed(mod, 2),
            gd::fixed(diff, 2),
            true
        )};
    }
};

// 11. PierceModifier ("pierce")
class PierceModifier final : public IAttachmentModifier<Modifier, int> {
public:
    std::string getId() const override { return std::string(GunProperties::PIERCE.name); }

    std::shared_ptr<JsonProperty<Modifier>> readJson(std::string_view json) const override {
        return readModifierField(json, "pierce");
    }

    CacheValue<int> initCache(ItemStackBase const&, resource::GunData const& gunData) const override {
        return CacheValue<int>{gunData.bulletData.pierce};
    }

    void eval(std::vector<Modifier> const& modifiers, CacheValue<int>& cache) const override {
        cache.setValue(gd::javaRound(AttachmentPropertyManager::eval(modifiers, cache.getValue())));
    }

    int getDiagramsDataSize() const override { return 1; }

    std::vector<DiagramsData> getPropertyDiagramsData(
        ItemStackBase const&, resource::GunData const& gunData, AttachmentCacheProperty const& cacheProperty
    ) const override {
        int const base = gunData.bulletData.pierce;
        int const mod  = cacheProperty.getCache(GunProperties::PIERCE);
        int const diff = mod - base;
        return {makeDiagramRow(
            "pierce",
            std::min(base / 5.0, 1.0),
            std::min(diff / 5.0, 1.0),
            diff,
            gd::whole(mod),
            gd::whole(diff),
            true
        )};
    }
};

// 12. RecoilPushModifier ("recoil_push")
class RecoilPushModifier final
    : public IAttachmentModifier<std::optional<GunRecoilPushData>, std::optional<GunRecoilPushData>> {
public:
    std::string getId() const override { return std::string(GunProperties::RECOIL_PUSH.name); }

    std::shared_ptr<JsonProperty<std::optional<GunRecoilPushData>>> readJson(std::string_view json) const override {
        auto obj = parseObject(json);
        if (!obj) return nullptr;
        auto const* push = gun::effectField(*obj, "recoil_push");
        if (!push || !push->is_object()) return nullptr;
        GunRecoilPushData v;
        if (auto const* f = gun::effectField(*push, "ground_strength"); f && f->is_number()) v.groundStrength = f->get<double>();
        if (auto const* f = gun::effectField(*push, "air_strength"); f && f->is_number()) v.airStrength = f->get<double>();
        if (auto const* f = gun::effectField(*push, "sneak_strength"); f && f->is_number()) v.sneakStrength = f->get<double>();
        if (auto const* f = gun::effectField(*push, "crawl_strength"); f && f->is_number()) v.crawlStrength = f->get<double>();
        if (auto const* f = gun::effectField(*push, "per_projectile"); f && f->is_boolean()) v.perProjectile = f->get<bool>();
        if (auto const* f = gun::effectField(*push, "projectile_multiplier"); f && f->is_number()) {
            v.projectileMultiplier = f->get<double>();
        }
        bool const finite = std::isfinite(v.groundStrength) && std::isfinite(v.airStrength)
                         && (!v.sneakStrength || std::isfinite(*v.sneakStrength))
                         && (!v.crawlStrength || std::isfinite(*v.crawlStrength))
                         && std::isfinite(v.projectileMultiplier);
        if (!finite) return nullptr;
        return std::make_shared<JsonProperty<std::optional<GunRecoilPushData>>>(std::optional{v});
    }

    CacheValue<std::optional<GunRecoilPushData>> initCache(
        ItemStackBase const&, resource::GunData const& gunData
    ) const override {
        return CacheValue<std::optional<GunRecoilPushData>>{gunData.recoilPushData};
    }

    void eval(
        std::vector<std::optional<GunRecoilPushData>> const& modifiedValues,
        CacheValue<std::optional<GunRecoilPushData>>&        cache
    ) const override {
        for (auto const& v : modifiedValues) {
            if (v) cache.setValue(v);
        }
    }
};

// 13. RecoilModifier ("recoil", optional "recoil_modifier")
class RecoilModifier final
    : public IAttachmentModifier<std::pair<Modifier, Modifier>, ParameterizedCachePair<float, float>> {
public:
    std::string getId() const override { return std::string(GunProperties::RECOIL.name); }
    std::string getOptionalFields() const override { return "recoil_modifier"; }

    std::shared_ptr<JsonProperty<std::pair<Modifier, Modifier>>> readJson(std::string_view json) const override {
        auto obj = parseObject(json);
        if (!obj) return nullptr;
        if (auto const* modern = gun::effectField(*obj, "recoil"); modern && modern->is_object()) {
            return std::make_shared<JsonProperty<std::pair<Modifier, Modifier>>>(std::pair{
                toApiModifier(gun::effectField(*modern, "pitch")),
                toApiModifier(gun::effectField(*modern, "yaw")),
            });
        }
        if (auto const* legacy = gun::effectField(*obj, "recoil_modifier"); legacy && legacy->is_object()) {
            Modifier pitch, yaw;
            pitch.percent = gun::effectNumber(gun::effectField(*legacy, "pitch"), 0.0);
            yaw.percent   = gun::effectNumber(gun::effectField(*legacy, "yaw"), 0.0);
            return std::make_shared<JsonProperty<std::pair<Modifier, Modifier>>>(std::pair{pitch, yaw});
        }
        return nullptr;
    }

    CacheValue<ParameterizedCachePair<float, float>> initCache(
        ItemStackBase const&, resource::GunData const& gunData
    ) const override {
        return CacheValue<ParameterizedCachePair<float, float>>{
            ParameterizedCachePair<float, float>::of(
                maxRecoilKeyFrame(gunData.recoil.pitch),
                maxRecoilKeyFrame(gunData.recoil.yaw)
            )
        };
    }

    void eval(
        std::vector<std::pair<Modifier, Modifier>> const& modifiedValues,
        CacheValue<ParameterizedCachePair<float, float>>& cache
    ) const override {
        std::vector<Modifier> pitchMods, yawMods;
        pitchMods.reserve(modifiedValues.size());
        yawMods.reserve(modifiedValues.size());
        for (auto const& [p, y] : modifiedValues) {
            pitchMods.push_back(p);
            yawMods.push_back(y);
        }
        cache.setValue(ParameterizedCachePair<float, float>::of(
            pitchMods,
            yawMods,
            cache.getValue().left().getDefaultValue(),
            cache.getValue().right().getDefaultValue()
        ));
    }

    int getDiagramsDataSize() const override { return 2; }

    std::vector<DiagramsData> getPropertyDiagramsData(
        ItemStackBase const&, resource::GunData const& gunData, AttachmentCacheProperty const& cacheProperty
    ) const override {
        auto const& recoilCache = cacheProperty.getCache(GunProperties::RECOIL);
        double const pitchBase  = recoilCache.left().getDefaultValue();
        double const pitchMod   = recoilCache.left().eval(maxRecoilKeyFrame(gunData.recoil.pitch));
        double const pitchDiff  = pitchMod - pitchBase;
        double const yawBase    = recoilCache.right().getDefaultValue();
        double const yawMod     = recoilCache.right().eval(maxRecoilKeyFrame(gunData.recoil.yaw));
        double const yawDiff    = yawMod - yawBase;
        return {
            makeDiagramRow(
                "pitch",
                std::min(pitchBase / 5.0, 1.0),
                std::min(pitchDiff / 5.0, 1.0),
                pitchDiff,
                gd::fixed(pitchMod, 2),
                gd::fixed(pitchDiff, 2),
                false
            ),
            makeDiagramRow(
                "yaw",
                std::min(yawBase / 5.0, 1.0),
                std::min(yawDiff / 5.0, 1.0),
                yawDiff,
                gd::fixed(yawMod, 2),
                gd::fixed(yawDiff, 2),
                false
            ),
        };
    }
};

// 14. RpmModifier ("rpm")
class RpmModifier final : public IAttachmentModifier<Modifier, int> {
public:
    std::string getId() const override { return std::string(GunProperties::ROUNDS_PER_MINUTE.name); }

    std::shared_ptr<JsonProperty<Modifier>> readJson(std::string_view json) const override {
        return readModifierField(json, "rpm");
    }

    CacheValue<int> initCache(ItemStackBase const& gunItem, resource::GunData const& gunData) const override {
        return CacheValue<int>{gunData.getRoundsPerMinute(currentFireMode(gunItem))};
    }

    void eval(std::vector<Modifier> const& modifiers, CacheValue<int>& cache) const override {
        cache.setValue(gd::javaRound(AttachmentPropertyManager::eval(modifiers, cache.getValue())));
    }

    int getDiagramsDataSize() const override { return 1; }

    std::vector<DiagramsData> getPropertyDiagramsData(
        ItemStackBase const& gunItem, resource::GunData const& gunData, AttachmentCacheProperty const& cacheProperty
    ) const override {
        auto const mode = currentFireMode(gunItem);
        int const  base = mode == item::FireMode::BURST
                            ? std::max(gunData.burstData.bpm, 1)
                            : gunData.getRoundsPerMinute(mode);
        int const  mod  = mode == item::FireMode::BURST
                            ? std::max(gunData.burstData.bpm, 1)
                            : cacheProperty.getCache(GunProperties::ROUNDS_PER_MINUTE);
        int const  diff = mod - base;
        return {makeDiagramRow(
            "rpm",
            std::min(base / 1200.0, 1.0),
            std::min(diff / 1200.0, 1.0),
            diff,
            gd::whole(mod) + "rpm",
            gd::whole(diff),
            true
        )};
    }
};

// 15. SilenceModifier ("silence")
class SilenceModifier final : public IAttachmentModifier<std::pair<Modifier, bool>, std::pair<int, bool>> {
public:
    std::string getId() const override { return std::string(GunProperties::SILENCE.name); }

    std::shared_ptr<JsonProperty<std::pair<Modifier, bool>>> readJson(std::string_view json) const override {
        auto obj = parseObject(json);
        if (!obj) return nullptr;
        auto const* sil = gun::effectField(*obj, "silence");
        if (!sil || !sil->is_object()) return nullptr;
        Modifier dist;
        if (auto const* d = gun::effectField(*sil, "distance"); d && !d->is_null()) {
            dist = toApiModifier(d);
        } else if (auto const* legacy = gun::effectField(*sil, "distance_addend"); legacy && !legacy->is_null()) {
            dist.addend = gun::effectNumber(legacy, 0.0);
        }
        bool useSilence = false;
        if (auto const* u = gun::effectField(*sil, "use_silence_sound"); u && u->is_boolean()) {
            useSilence = u->get<bool>();
        }
        return std::make_shared<JsonProperty<std::pair<Modifier, bool>>>(std::pair{dist, useSilence});
    }

    CacheValue<std::pair<int, bool>> initCache(ItemStackBase const&, resource::GunData const&) const override {
        return CacheValue<std::pair<int, bool>>{std::pair{currentConfig().defaultFireSoundDistance, false}};
    }

    void eval(
        std::vector<std::pair<Modifier, bool>> const& modifiedValues,
        CacheValue<std::pair<int, bool>>&             cache
    ) const override {
        std::vector<Modifier> distMods;
        std::vector<bool>     useMods;
        distMods.reserve(modifiedValues.size());
        useMods.reserve(modifiedValues.size());
        for (auto const& [d, u] : modifiedValues) {
            distMods.push_back(d);
            useMods.push_back(u);
        }
        auto const [baseDist, baseUse] = cache.getValue();
        int const  evalDist            = gd::javaRound(AttachmentPropertyManager::eval(distMods, baseDist));
        bool const evalUse             = AttachmentPropertyManager::eval(useMods, baseUse);
        cache.setValue({evalDist, evalUse});
    }
};

// 16. WeightModifier ("weight_modifier", optional "weight")
class WeightModifier final : public IAttachmentModifier<Modifier, float> {
public:
    std::string getId() const override { return std::string(GunProperties::WEIGHT.name); }
    std::string getOptionalFields() const override { return "weight"; }

    std::shared_ptr<JsonProperty<Modifier>> readJson(std::string_view json) const override {
        return readModifierField(json, "weight_modifier", "weight");
    }

    CacheValue<float> initCache(ItemStackBase const&, resource::GunData const& gunData) const override {
        return CacheValue<float>{gunData.weight};
    }

    void eval(std::vector<Modifier> const& modifiers, CacheValue<float>& cache) const override {
        cache.setValue(static_cast<float>(AttachmentPropertyManager::eval(modifiers, cache.getValue())));
    }

    int getDiagramsDataSize() const override { return 1; }

    std::vector<DiagramsData> getPropertyDiagramsData(
        ItemStackBase const&, resource::GunData const& gunData, AttachmentCacheProperty const& cacheProperty
    ) const override {
        float const base = gunData.weight;
        float const mod  = cacheProperty.getCache(GunProperties::WEIGHT);
        float const diff = mod - base;
        return {makeDiagramRow(
            "weight",
            std::min(base / 20.0, 1.0),
            std::min(diff / 20.0, 1.0),
            diff,
            gd::fixed(mod, 2) + "kg",
            gd::fixed(diff, 2),
            false
        )};
    }
};

// 17. ExtraMovementModifier ("movement_speed")
class ExtraMovementModifier final : public IAttachmentModifier<MoveSpeed, MoveSpeed> {
public:
    std::string getId() const override { return std::string(GunProperties::MOVE_SPEED.name); }

    std::shared_ptr<JsonProperty<MoveSpeed>> readJson(std::string_view json) const override {
        auto obj = parseObject(json);
        if (!obj) return nullptr;
        auto const* ms = gun::effectField(*obj, "movement_speed");
        if (!ms || !ms->is_object()) return nullptr;
        MoveSpeed out;
        out.baseMultiplier   = static_cast<float>(gun::effectNumber(gun::effectField(*ms, "base"), 0.0));
        out.aimMultiplier    = static_cast<float>(gun::effectNumber(gun::effectField(*ms, "aim"), 0.0));
        out.reloadMultiplier = static_cast<float>(gun::effectNumber(gun::effectField(*ms, "reload"), 0.0));
        return std::make_shared<JsonProperty<MoveSpeed>>(out);
    }

    CacheValue<MoveSpeed> initCache(ItemStackBase const&, resource::GunData const& gunData) const override {
        return CacheValue<MoveSpeed>{gunData.moveSpeed};
    }

    void eval(std::vector<MoveSpeed> const& modifiers, CacheValue<MoveSpeed>& cache) const override {
        cache.setValue(MoveSpeed::of(cache.getValue(), modifiers));
    }
};

} // namespace

void setBuiltInRuntimeHooks(BuiltInRuntimeHooks hooks) noexcept {
    gReadFireMode.store(hooks.readFireMode, std::memory_order_release);
    gReadConfig.store(hooks.readConfig, std::memory_order_release);
}

ScopedEvalContext::ScopedEvalContext(std::optional<LogicalSide> side, std::optional<item::FireMode> fireMode)
    : mPrevSide(tSideOverride), mPrevFireMode(tFireModeOverride) {
    if (side) tSideOverride = side;
    if (fireMode) tFireModeOverride = fireMode;
}

ScopedEvalContext::~ScopedEvalContext() {
    tSideOverride     = mPrevSide;
    tFireModeOverride = mPrevFireMode;
}

std::vector<std::pair<std::string, std::shared_ptr<IAttachmentModifierBase>>> createBuiltInModifiers() {
    std::vector<std::pair<std::string, std::shared_ptr<IAttachmentModifierBase>>> out;
    out.reserve(17);
    auto add = [&](std::shared_ptr<IAttachmentModifierBase> mod) {
        auto id = mod->getId();
        out.emplace_back(std::move(id), std::move(mod));
    };
    // Exact Java AttachmentPropertyManager.registerModifier() order.
    add(std::make_shared<AdsModifier>());
    add(std::make_shared<AmmoSpeedModifier>());
    add(std::make_shared<ArmorIgnoreModifier>());
    add(std::make_shared<DamageModifier>());
    add(std::make_shared<EffectiveRangeModifier>());
    add(std::make_shared<ExplosionModifier>());
    add(std::make_shared<HeadShotModifier>());
    add(std::make_shared<IgniteModifier>());
    add(std::make_shared<InaccuracyModifier>());
    add(std::make_shared<KnockbackModifier>());
    add(std::make_shared<PierceModifier>());
    add(std::make_shared<RecoilPushModifier>());
    add(std::make_shared<RecoilModifier>());
    add(std::make_shared<RpmModifier>());
    add(std::make_shared<SilenceModifier>());
    add(std::make_shared<WeightModifier>());
    add(std::make_shared<ExtraMovementModifier>());
    return out;
}

} // namespace tacz::api::modifier::internal
