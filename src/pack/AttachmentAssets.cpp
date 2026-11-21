#include "pack/AttachmentAssets.h"
#include "pack/GunPackParser.h"

namespace tacz::pack {
namespace {
AttachmentAssets loadAssets(GunPackRegistry const& packs,ResourceId const& modelId,ResourceId const& textureId,char const* kind) {
    auto text=packs.readFile(assetPath(modelId,"geo_models",".json"),ResourceLookup::Direct);
    auto png=packs.readFile(assetPath(textureId,"textures",".png"),ResourceLookup::Direct);
    if (!text || !png) throw ParseError(std::string(kind)+" model/texture file missing");
    auto model=model::parseGeoModel(parseJsonText(*text));
    if (model.bones.empty()) throw ParseError(std::string("empty ")+kind+" model");
    return {modelId,textureId,std::move(model),std::move(*png)};
}

AttachmentAssets loadAssets(GunPackRegistry const& packs,AttachmentDisplay const* display,char const* kind) {
    if (!display || !display->model || !display->texture) throw ParseError(std::string(kind)+" model/texture not declared");
    return loadAssets(packs,*display->model,*display->texture,kind);
}

ResourceId ammoResourceId(nlohmann::json const& value, char const* field) {
    if (value.is_string()) {
        if (auto id = ResourceId::parse(value.get_ref<std::string const&>())) return *id;
    }
    throw ParseError(std::string("invalid ammo display ") + field + " resource id");
}

std::optional<std::array<float, 3>> ammoThirdPersonScale(nlohmann::json const& display) {
    auto transform = display.find("transform");
    if (transform == display.end() || transform->is_null()) return std::nullopt;
    if (!transform->is_object()) throw ParseError("ammo display transform must be an object");
    auto scale = transform->find("scale");
    if (scale == transform->end() || scale->is_null()) return std::nullopt;
    if (!scale->is_object()) throw ParseError("ammo display transform.scale must be an object");
    auto thirdPerson = scale->find("thirdperson");
    if (thirdPerson == scale->end() || thirdPerson->is_null()) return std::nullopt;
    if (!thirdPerson->is_array() || thirdPerson->size() < 3) {
        throw ParseError("ammo display transform.scale.thirdperson requires three numeric components");
    }
    std::array<float, 3> result;
    for (size_t i = 0; i < result.size(); ++i) {
        if (!(*thirdPerson)[i].is_number()) throw ParseError("ammo display transform.scale.thirdperson must be numeric");
        result[i] = (*thirdPerson)[i].get<float>();
    }
    return result;
}
}

RenderAttachments resolveRenderAttachments(GunPackRegistry const& packs,gun::InstalledAttachments const& raw) {
    RenderAttachments result{};
    for (size_t i=0;i<raw.size();++i) {
        auto id=ResourceId::parse(raw[i]);
        auto entry=id ? packs.attachment(*id) : nullptr;
        // Unknown IDs cannot suppress the gun's default geometry.
        if (entry && (entry->index.type==gun::AttachmentTypes[i].serialized || entry->index.type==gun::AttachmentTypes[i].constant)) result[i]=id;
    }
    return result;
}
AttachmentAssets loadAttachmentAssets(GunPackRegistry const& packs,ResourceId const& id) {
    auto entry=packs.attachment(id);
    auto display=entry && entry->index.display ? packs.attachmentDisplay(*entry->index.display) : nullptr;
    return loadAssets(packs,display,"attachment");
}
SlotAdapterAssets loadSlotAdapterAssets(GunPackRegistry const& packs,ResourceId const& id) {
    auto entry=packs.slotAdapter(id);
    auto display=entry && entry->index.display ? packs.slotAdapterDisplay(*entry->index.display) : nullptr;
    auto assets=loadAssets(packs,display,"slot adapter");
    return {std::move(assets.modelId),std::move(assets.textureId),std::move(assets.model),std::move(assets.png),display->mountOffset};
}

std::optional<AmmoModelAssets> loadAmmoModelAssets(GunPackRegistry const& packs, ResourceId const& id) {
    auto const* entry = packs.ammo(id);
    if (!entry || !entry->index.display) return std::nullopt;
    auto text = packs.readFile(assetPath(*entry->index.display, "display/ammo", ".json"), ResourceLookup::Listed);
    if (!text) throw ParseError("ammo display file missing");

    try {
        auto display = parseJsonText(*text);
        if (!display.is_object()) throw ParseError("ammo display must be an object");
        auto modelId = display.find("model");
        auto textureId = display.find("texture");
        if (modelId == display.end() || modelId->is_null() || textureId == display.end() || textureId->is_null()) {
            return std::nullopt;
        }
        auto scale = ammoThirdPersonScale(display);
        auto assets = loadAssets(packs, ammoResourceId(*modelId, "model"), ammoResourceId(*textureId, "texture"), "ammo");
        return AmmoModelAssets{std::move(assets.modelId), std::move(assets.textureId), std::move(assets.model),
            std::move(assets.png), scale};
    } catch (model::ModelError const& e) {
        throw ParseError(e.what());
    } catch (nlohmann::json::exception const& e) {
        throw ParseError(e.what());
    }
}
}
