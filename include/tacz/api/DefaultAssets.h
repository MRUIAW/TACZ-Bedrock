#pragma once

#include <string_view>

#include "tacz/api/ResourceLocation.h"

namespace tacz::api {

// Mirrors com.tacz.guns.api.DefaultAssets.
struct DefaultAssets final {
    static constexpr std::string_view DEFAULT_GUN_ID_STR                = "tacz:ak47";
    static constexpr std::string_view DEFAULT_GUN_DISPLAY_ID_STR        = "tacz:default";
    static constexpr std::string_view DEFAULT_AMMO_ID_STR               = "tacz:762x39";
    static constexpr std::string_view DEFAULT_ATTACHMENT_ID_STR         = "tacz:sight_sro_dot";
    static constexpr std::string_view DEFAULT_ATTACHMENT_SKIN_ID_STR    = "tacz:sight_sro_dot_blue";
    static constexpr std::string_view EMPTY_ATTACHMENT_SKIN_ID_STR      = "tacz:empty";
    static constexpr std::string_view DEFAULT_BLOCK_ID_STR              = "tacz:gun_smith_table";
    static constexpr std::string_view EMPTY_GUN_ID_STR                  = "tacz:empty";
    static constexpr std::string_view EMPTY_AMMO_ID_STR                 = "tacz:empty";
    static constexpr std::string_view EMPTY_ATTACHMENT_ID_STR           = "tacz:empty";
    static constexpr std::string_view EMPTY_BLOCK_ID_STR                = "tacz:empty";

    static ResourceLocation defaultGunId() { return {"tacz", "ak47"}; }
    static ResourceLocation defaultGunDisplayId() { return {"tacz", "default"}; }
    static ResourceLocation defaultAmmoId() { return {"tacz", "762x39"}; }
    static ResourceLocation defaultAttachmentId() { return {"tacz", "sight_sro_dot"}; }
    static ResourceLocation defaultAttachmentSkinId() { return {"tacz", "sight_sro_dot_blue"}; }
    static ResourceLocation defaultBlockId() { return {"tacz", "gun_smith_table"}; }
    static ResourceLocation emptyGunId() { return {"tacz", "empty"}; }
    static ResourceLocation emptyAmmoId() { return {"tacz", "empty"}; }
    static ResourceLocation emptyAttachmentId() { return {"tacz", "empty"}; }
    static ResourceLocation emptyBlockId() { return {"tacz", "empty"}; }
    static ResourceLocation emptyAttachmentSkinId() { return {"tacz", "empty"}; }

    static bool isEmptyGunId(ResourceLocation const& id) { return id.empty() || id == emptyGunId(); }
    static bool isEmptyAmmoId(ResourceLocation const& id) { return id.empty() || id == emptyAmmoId(); }
    static bool isEmptyAttachmentId(ResourceLocation const& id) { return id.empty() || id == emptyAttachmentId(); }
    static bool isEmptyBlockId(ResourceLocation const& id) { return id.empty() || id == emptyBlockId(); }
};

} // namespace tacz::api
