#pragma once

#include <any>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include "tacz/api/modifier/ParameterizedCachePair.h"

namespace tacz::api::modifier {

// Mirrors com.tacz.guns.api.gun.InaccuracyType (ordinal order).
enum class InaccuracyType : uint8_t { STAND = 0, MOVE = 1, SNEAK = 2, LIE = 3, AIM = 4 };

// Mirrors com.tacz.guns.resource.pojo.data.gun.ExtraDamage.DistanceDamagePair.
struct DistanceDamagePair {
    float distance = 0.0f;
    float damage   = 0.0f;
};

// Mirrors com.tacz.guns.resource.pojo.data.gun.ExplosionData.
struct ExplosionData {
    bool  explode      = false;
    float radius       = 0.5f;
    float damage       = 2.0f;
    bool  knockback    = false;
    bool  destroyBlock = false;
    float delay        = 30.0f; // seconds
};

// Mirrors com.tacz.guns.resource.pojo.data.gun.Ignite.
struct Ignite {
    bool igniteEntity = false;
    bool igniteBlock  = false;
};

// Mirrors com.tacz.guns.resource.pojo.data.gun.MoveSpeed.
struct MoveSpeed {
    float baseMultiplier   = 0.0f;
    float aimMultiplier    = 0.0f;
    float reloadMultiplier = 0.0f;
};

// Mirrors com.tacz.guns.resource.pojo.data.gun.GunRecoilPushData (raw fields, unclamped).
struct GunRecoilPushData {
    double                groundStrength       = 0.0;
    double                airStrength          = 0.0;
    std::optional<double> sneakStrength;
    std::optional<double> crawlStrength;
    bool                  perProjectile        = false;
    double                projectileMultiplier = 1.0;
};

// Mirrors com.tacz.guns.resource.modifier.AttachmentCacheProperty: the shooter's held gun with every
// installed attachment modifier applied, built by AttachmentPropertyManager.postChangeEvent.
// Java's getCache(id) / setCache(GunProperty, value) map to the typed fields below (field = GunProperties
// name); modifiers registered through AttachmentPropertyManager::registerModifier live in `custom`,
// keyed by their id and holding their cache type K.
// Values are the raw cache values, exactly as Java keeps them: clamps (armor ignore 0..1, head shot >= 0,
// knockback >= 0, pierce >= 1, rpm 1..1200) are applied by the readers, not here.
class AttachmentCacheProperty {
public:
    float                                    ads = 0.2f;            // "ads"
    float                                    ammoSpeed = 0.0f;      // "ammo_speed"
    float                                    armorIgnore = 0.0f;    // "armor_ignore"
    std::vector<DistanceDamagePair>          damage;                // "damage"
    float                                    effectiveRange = 0.0f; // "effective_range"
    ExplosionData                            explosion;             // "explosion"
    float                                    headShot = 0.0f;       // "head_shot"
    Ignite                                   ignite;                // "ignite"
    std::map<InaccuracyType, float>          inaccuracy;            // "inaccuracy"
    float                                    knockback = 0.0f;      // "knockback"
    int                                      pierce = 1;            // "pierce"
    std::optional<GunRecoilPushData>         recoilPush;            // "recoil_push"
    ParameterizedCachePair<float, float>     recoil;                // "recoil" (pitch, yaw)
    int                                      rpm = 300;             // "rpm"
    std::pair<int, bool>                     silence{64, false};    // "silence" (distance, use silence sound)
    float                                    weight = 0.0f;         // "weight_modifier"
    MoveSpeed                                moveSpeed;             // "movement_speed"
    std::unordered_map<std::string, std::any> custom;              // registered custom modifiers

    // Typed access to a custom modifier cache; nullptr when absent or of another type.
    template <class T>
    [[nodiscard]] T const* getCustomCache(std::string_view id) const {
        auto it = custom.find(std::string(id));
        return it == custom.end() ? nullptr : std::any_cast<T>(&it->second);
    }
    template <class T>
    [[nodiscard]] T* getCustomCache(std::string_view id) {
        auto it = custom.find(std::string(id));
        return it == custom.end() ? nullptr : std::any_cast<T>(&it->second);
    }
    template <class T>
    void setCustomCache(std::string_view id, T value) {
        custom[std::string(id)] = std::move(value);
    }
};

} // namespace tacz::api::modifier
