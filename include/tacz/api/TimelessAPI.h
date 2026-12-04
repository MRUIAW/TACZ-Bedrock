#pragma once

#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "tacz/api/Macro.h"
#include "tacz/api/ResourceLocation.h"
#include "tacz/api/item/FireMode.h"
#include "tacz/api/item/attachment/AttachmentType.h"

namespace tacz::api {

// Public read-only views of loaded pack indices (mirrors Java Common*Index).
struct CommonGunIndexView {
    ResourceLocation              id;
    std::string                   name;
    std::string                   type;     // "rifle", "pistol", "sniper", "shotgun", "smg", "rpg", "mg"
    std::string                   itemType; // default "modern_kinetic"
    std::string                   packName;
    ResourceLocation              displayId;
    ResourceLocation              ammoId;
    int                           ammoAmount      = 0;
    int                           rpm             = 0;
    float                         damage          = 0.f;
    float                         bulletSpeed     = 0.f;
    float                         aimTime         = 0.f;
    float                         drawTime        = 0.f;
    float                         putAwayTime     = 0.f;
    float                         sprintTime      = 0.f;
    bool                          canCrawl        = true;
    bool                          hasHeatData     = false;
    std::vector<item::FireMode>   fireModes;
};

struct CommonAmmoIndexView {
    ResourceLocation id;
    std::string      name;
    std::string      packName;
    int              stackSize = 60;
};

struct CommonAttachmentIndexView {
    ResourceLocation     id;
    std::string          name;
    std::string          packName;
    item::AttachmentType type   = item::AttachmentType::NONE;
    bool                 hidden = false;
};

struct CommonAttachmentVariantIndexView {
    ResourceLocation              id;
    std::string                   name;
    std::string                   packName;
    std::vector<ResourceLocation> targets;
};

struct CommonSlotAdapterIndexView {
    ResourceLocation     id;
    std::string          name;
    std::string          packName;
    item::AttachmentType type = item::AttachmentType::NONE;
};

struct CommonBlockIndexView {
    ResourceLocation id;
    std::string      name;
    std::string      packName;
    int              tabs = 0;
};

struct GunSmithTableRecipeView {
    ResourceLocation id;
    std::string      resultType; // "gun", "ammo", "attachment", "custom"
    ResourceLocation resultId;
    int              resultCount = 1;
    std::string      group;
};

// Mirrors com.tacz.guns.api.TimelessAPI (Phase 1: common index & recipe queries).
class TimelessAPI final {
public:
    TACZ_NDAPI static std::optional<CommonGunIndexView>               getCommonGunIndex(ResourceLocation const& gunId);
    TACZ_NDAPI static std::optional<CommonAmmoIndexView>              getCommonAmmoIndex(ResourceLocation const& ammoId);
    TACZ_NDAPI static std::optional<CommonAttachmentIndexView>        getCommonAttachmentIndex(ResourceLocation const& attachmentId);
    TACZ_NDAPI static std::optional<CommonAttachmentVariantIndexView> getCommonAttachmentVariantIndex(ResourceLocation const& variantId);
    TACZ_NDAPI static std::optional<CommonSlotAdapterIndexView>       getCommonSlotAdapterIndex(ResourceLocation const& adapterId);
    TACZ_NDAPI static std::optional<CommonBlockIndexView>             getCommonBlockIndex(ResourceLocation const& blockId);
    TACZ_NDAPI static std::optional<GunSmithTableRecipeView>          getRecipe(ResourceLocation const& recipeId);

    TACZ_NDAPI static std::vector<std::pair<ResourceLocation, CommonGunIndexView>>               getAllCommonGunIndex();
    TACZ_NDAPI static std::vector<std::pair<ResourceLocation, CommonAmmoIndexView>>              getAllCommonAmmoIndex();
    TACZ_NDAPI static std::vector<std::pair<ResourceLocation, CommonAttachmentIndexView>>        getAllCommonAttachmentIndex();
    TACZ_NDAPI static std::vector<std::pair<ResourceLocation, CommonAttachmentVariantIndexView>> getAllCommonAttachmentVariantIndex();
    TACZ_NDAPI static std::vector<std::pair<ResourceLocation, CommonSlotAdapterIndexView>>       getAllCommonSlotAdapterIndex();
    TACZ_NDAPI static std::vector<std::pair<ResourceLocation, CommonBlockIndexView>>             getAllCommonBlockIndex();
    TACZ_NDAPI static std::vector<std::pair<ResourceLocation, GunSmithTableRecipeView>>          getAllRecipes();
};

} // namespace tacz::api
