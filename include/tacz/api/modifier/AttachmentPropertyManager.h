#pragma once

#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "tacz/api/Macro.h"
#include "tacz/api/modifier/IAttachmentModifier.h"
#include "tacz/api/modifier/Modifier.h"

class Actor;
class ItemStackBase;

namespace tacz::api::modifier {

// Effective computed gun stats after applying installed attachments.
struct GunModifierSnapshot {
    int    rpm                = 300;
    float  damage             = 0.0f;
    float  effectiveRange     = 0.0f;
    float  headshotMultiplier = 0.0f;
    float  armorIgnore        = 0.0f;
    float  ammoSpeed          = 0.0f;
    float  aimTime            = 0.0f;
    float  weight             = 0.0f;
    int    silenceDistance    = 64;
    bool   useSilenceSound    = false;
    int    maxAmmoCount       = 0;
    bool   valid              = false;
};

// Mirrors com.tacz.guns.resource.modifier.AttachmentPropertyManager.
class AttachmentPropertyManager {
public:
    TACZ_API static void registerModifier(std::shared_ptr<IAttachmentModifierBase> modifier);
    TACZ_API static bool unregisterModifier(std::string_view id);

    [[nodiscard]] TACZ_API static std::shared_ptr<IAttachmentModifierBase> getModifier(std::string_view id);
    [[nodiscard]] TACZ_API static std::vector<std::shared_ptr<IAttachmentModifierBase>> getAllModifiers();

    // Evaluates a list of TaCZ attachment modifiers (arithmetic + Lua function scripts).
    [[nodiscard]] TACZ_API static double eval(std::vector<Modifier> const& modifiers, double defaultValue);
    [[nodiscard]] TACZ_API static double eval(Modifier const& modifier, double defaultValue);

    // Computes effective gun properties with installed attachments applied.
    [[nodiscard]] TACZ_API static GunModifierSnapshot computeGunSnapshot(ItemStackBase const& gun);

    // Java AttachmentPropertyManager.postChangeEvent: builds a new AttachmentCacheProperty for `gun`
    // (built-in and registered modifiers), posts AttachmentPropertyEvent, runs the gun script's
    // modify_cached_property hook and stores the result as the shooter's IGunOperator cache.
    // Does nothing when `gun` is not a known gun. The local player on a client updates the client cache.
    TACZ_API static void postChangeEvent(Actor& shooter, ItemStackBase const& gun);
};

} // namespace tacz::api::modifier
