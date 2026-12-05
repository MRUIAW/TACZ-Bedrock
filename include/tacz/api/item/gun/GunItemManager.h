#pragma once

#include <string>
#include <string_view>

namespace tacz::api::item::gun {

// Documented stub mirroring com.tacz.guns.api.item.gun.GunItemManager.
//
// In Java TaCZ (Forge), GunItemManager maps gun item_type strings (e.g. "modern_kinetic")
// to Forge RegistryObject<AbstractGunItem> instances.
// In Bedrock Edition, all TaCZ guns use the single item identifier "tacz:modern_kinetic_gun".
class GunItemManager {
public:
    static constexpr std::string_view DEFAULT_GUN_ITEM_TYPE = "modern_kinetic";
    static constexpr std::string_view BEDROCK_GUN_ITEM_ID   = "tacz:modern_kinetic_gun";

    [[nodiscard]] static bool isRegisteredGunItemType(std::string_view itemType) noexcept {
        return itemType.empty() || itemType == DEFAULT_GUN_ITEM_TYPE;
    }

    [[nodiscard]] static std::string getBedrockItemId(std::string_view /*itemType*/) {
        return std::string(BEDROCK_GUN_ITEM_ID);
    }
};

} // namespace tacz::api::item::gun
