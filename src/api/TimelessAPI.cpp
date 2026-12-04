#include "tacz/api/TimelessAPI.h"

#include "mod/TaczMod.h"
#include "pack/GunPackLoader.h"

namespace tacz::api {
namespace {

pack::ResourceId toPackId(ResourceLocation const& id) { return pack::ResourceId{id.ns, id.path}; }

ResourceLocation fromPackId(pack::ResourceId const& id) { return ResourceLocation{id.ns, id.path}; }

item::FireMode toApiFireMode(pack::FireMode mode) {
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

CommonGunIndexView makeGunView(pack::GunEntry const& e) {
    CommonGunIndexView v;
    v.id          = fromPackId(e.id);
    v.name        = e.index.name;
    v.type        = e.index.type;
    v.itemType    = e.index.itemType;
    v.packName    = e.packName;
    if (e.index.display) v.displayId = fromPackId(*e.index.display);
    if (e.data.ammoId) v.ammoId = fromPackId(*e.data.ammoId);
    v.ammoAmount  = e.data.ammoAmount;
    v.rpm         = e.data.rpm;
    v.damage      = e.data.bullet.damage;
    v.bulletSpeed = e.data.bullet.speed;
    v.aimTime     = e.data.aimTime;
    v.drawTime    = e.data.drawTime;
    v.putAwayTime = e.data.putAwayTime;
    v.sprintTime  = e.data.sprintTime;
    v.canCrawl    = e.data.canCrawl;
    v.hasHeatData = e.data.heat.has_value();
    v.fireModes.reserve(e.data.fireModes.size());
    for (auto const& m : e.data.fireModes) {
        v.fireModes.push_back(m ? toApiFireMode(*m) : item::FireMode::UNKNOWN);
    }
    return v;
}

CommonAmmoIndexView makeAmmoView(pack::AmmoEntry const& e) {
    CommonAmmoIndexView v;
    v.id        = fromPackId(e.id);
    v.name      = e.index.name;
    v.packName  = e.packName;
    v.stackSize = e.index.stackSize;
    return v;
}

CommonAttachmentIndexView makeAttachmentView(pack::AttachmentEntry const& e) {
    CommonAttachmentIndexView v;
    v.id       = fromPackId(e.id);
    v.name     = e.index.name;
    v.packName = e.packName;
    v.type     = item::attachmentTypeFromName(e.index.type);
    v.hidden   = e.index.hidden;
    return v;
}

CommonAttachmentVariantIndexView makeVariantView(pack::VariantEntry const& e) {
    CommonAttachmentVariantIndexView v;
    v.id       = fromPackId(e.id);
    v.name     = e.index.name;
    v.packName = e.packName;
    v.targets.reserve(e.index.targets.size());
    for (auto const& t : e.index.targets) v.targets.push_back(fromPackId(t));
    return v;
}

CommonSlotAdapterIndexView makeSlotAdapterView(pack::SlotAdapterEntry const& e) {
    CommonSlotAdapterIndexView v;
    v.id       = fromPackId(e.id);
    v.name     = e.index.name;
    v.packName = e.packName;
    v.type     = item::attachmentTypeFromName(e.slot);
    return v;
}

CommonBlockIndexView makeBlockView(pack::BlockEntry const& e) {
    CommonBlockIndexView v;
    v.id       = fromPackId(e.id);
    v.name     = e.index.name;
    v.packName = e.packName;
    v.tabs     = static_cast<int>(e.data.tabs.size());
    return v;
}

GunSmithTableRecipeView makeRecipeView(pack::WorkbenchRecipe const& r, pack::GunPackRegistry const& packs) {
    GunSmithTableRecipeView v;
    v.id          = fromPackId(r.id);
    v.resultId    = fromPackId(r.result.id);
    v.resultCount = r.result.count;
    v.group       = r.effectiveGroup(packs).toString();
    switch (r.result.kind) {
    case pack::RecipeResultKind::Gun:
        v.resultType = "gun";
        break;
    case pack::RecipeResultKind::Ammo:
        v.resultType = "ammo";
        break;
    case pack::RecipeResultKind::Attachment:
        v.resultType = "attachment";
        break;
    default:
        v.resultType = "custom";
        break;
    }
    return v;
}

} // namespace

std::optional<CommonGunIndexView> TimelessAPI::getCommonGunIndex(ResourceLocation const& gunId) {
    auto packs = TaczMod::getInstance().gunPacksSnapshot();
    if (!packs) return std::nullopt;
    if (auto const* e = packs->gun(toPackId(gunId))) return makeGunView(*e);
    return std::nullopt;
}

std::optional<CommonAmmoIndexView> TimelessAPI::getCommonAmmoIndex(ResourceLocation const& ammoId) {
    auto packs = TaczMod::getInstance().gunPacksSnapshot();
    if (!packs) return std::nullopt;
    if (auto const* e = packs->ammo(toPackId(ammoId))) return makeAmmoView(*e);
    return std::nullopt;
}

std::optional<CommonAttachmentIndexView> TimelessAPI::getCommonAttachmentIndex(ResourceLocation const& attachmentId) {
    auto packs = TaczMod::getInstance().gunPacksSnapshot();
    if (!packs) return std::nullopt;
    if (auto const* e = packs->attachment(toPackId(attachmentId))) return makeAttachmentView(*e);
    return std::nullopt;
}

std::optional<CommonAttachmentVariantIndexView>
TimelessAPI::getCommonAttachmentVariantIndex(ResourceLocation const& variantId) {
    auto packs = TaczMod::getInstance().gunPacksSnapshot();
    if (!packs) return std::nullopt;
    if (auto const* e = packs->variant(toPackId(variantId))) return makeVariantView(*e);
    return std::nullopt;
}

std::optional<CommonSlotAdapterIndexView>
TimelessAPI::getCommonSlotAdapterIndex(ResourceLocation const& adapterId) {
    auto packs = TaczMod::getInstance().gunPacksSnapshot();
    if (!packs) return std::nullopt;
    if (auto const* e = packs->slotAdapter(toPackId(adapterId))) return makeSlotAdapterView(*e);
    return std::nullopt;
}

std::optional<CommonBlockIndexView> TimelessAPI::getCommonBlockIndex(ResourceLocation const& blockId) {
    auto packs = TaczMod::getInstance().gunPacksSnapshot();
    if (!packs) return std::nullopt;
    if (auto const* e = packs->block(toPackId(blockId))) return makeBlockView(*e);
    return std::nullopt;
}

std::optional<GunSmithTableRecipeView> TimelessAPI::getRecipe(ResourceLocation const& recipeId) {
    auto packs = TaczMod::getInstance().gunPacksSnapshot();
    if (!packs) return std::nullopt;
    if (auto const* r = packs->recipe(toPackId(recipeId))) return makeRecipeView(*r, *packs);
    return std::nullopt;
}

std::vector<std::pair<ResourceLocation, CommonGunIndexView>> TimelessAPI::getAllCommonGunIndex() {
    std::vector<std::pair<ResourceLocation, CommonGunIndexView>> out;
    auto packs = TaczMod::getInstance().gunPacksSnapshot();
    if (!packs) return out;
    out.reserve(packs->guns().size());
    for (auto const& [id, e] : packs->guns()) out.emplace_back(fromPackId(id), makeGunView(e));
    return out;
}

std::vector<std::pair<ResourceLocation, CommonAmmoIndexView>> TimelessAPI::getAllCommonAmmoIndex() {
    std::vector<std::pair<ResourceLocation, CommonAmmoIndexView>> out;
    auto packs = TaczMod::getInstance().gunPacksSnapshot();
    if (!packs) return out;
    out.reserve(packs->ammos().size());
    for (auto const& [id, e] : packs->ammos()) out.emplace_back(fromPackId(id), makeAmmoView(e));
    return out;
}

std::vector<std::pair<ResourceLocation, CommonAttachmentIndexView>> TimelessAPI::getAllCommonAttachmentIndex() {
    std::vector<std::pair<ResourceLocation, CommonAttachmentIndexView>> out;
    auto packs = TaczMod::getInstance().gunPacksSnapshot();
    if (!packs) return out;
    out.reserve(packs->attachments().size());
    for (auto const& [id, e] : packs->attachments()) out.emplace_back(fromPackId(id), makeAttachmentView(e));
    return out;
}

std::vector<std::pair<ResourceLocation, CommonAttachmentVariantIndexView>>
TimelessAPI::getAllCommonAttachmentVariantIndex() {
    std::vector<std::pair<ResourceLocation, CommonAttachmentVariantIndexView>> out;
    auto packs = TaczMod::getInstance().gunPacksSnapshot();
    if (!packs) return out;
    out.reserve(packs->variants().size());
    for (auto const& [id, e] : packs->variants()) out.emplace_back(fromPackId(id), makeVariantView(e));
    return out;
}

std::vector<std::pair<ResourceLocation, CommonSlotAdapterIndexView>> TimelessAPI::getAllCommonSlotAdapterIndex() {
    std::vector<std::pair<ResourceLocation, CommonSlotAdapterIndexView>> out;
    auto packs = TaczMod::getInstance().gunPacksSnapshot();
    if (!packs) return out;
    out.reserve(packs->slotAdapters().size());
    for (auto const& [id, e] : packs->slotAdapters()) out.emplace_back(fromPackId(id), makeSlotAdapterView(e));
    return out;
}

std::vector<std::pair<ResourceLocation, CommonBlockIndexView>> TimelessAPI::getAllCommonBlockIndex() {
    std::vector<std::pair<ResourceLocation, CommonBlockIndexView>> out;
    auto packs = TaczMod::getInstance().gunPacksSnapshot();
    if (!packs) return out;
    out.reserve(packs->blocks().size());
    for (auto const& [id, e] : packs->blocks()) out.emplace_back(fromPackId(id), makeBlockView(e));
    return out;
}

std::vector<std::pair<ResourceLocation, GunSmithTableRecipeView>> TimelessAPI::getAllRecipes() {
    std::vector<std::pair<ResourceLocation, GunSmithTableRecipeView>> out;
    auto packs = TaczMod::getInstance().gunPacksSnapshot();
    if (!packs) return out;
    out.reserve(packs->recipes().size());
    for (auto const& [id, r] : packs->recipes()) out.emplace_back(fromPackId(id), makeRecipeView(r, *packs));
    return out;
}

} // namespace tacz::api
