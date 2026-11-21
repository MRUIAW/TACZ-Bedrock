#include "pack/AttachmentAssets.h"
#include "pack/GunPackParser.h"

namespace tacz::pack {
namespace {
AttachmentAssets loadAssets(GunPackRegistry const& packs,AttachmentDisplay const* display,char const* kind) {
    if (!display || !display->model || !display->texture) throw ParseError(std::string(kind)+" model/texture not declared");
    auto text=packs.readFile(assetPath(*display->model,"geo_models",".json"),ResourceLookup::Direct);
    auto png=packs.readFile(assetPath(*display->texture,"textures",".png"),ResourceLookup::Direct);
    if (!text || !png) throw ParseError(std::string(kind)+" model/texture file missing");
    auto model=model::parseGeoModel(parseJsonText(*text));
    if (model.bones.empty()) throw ParseError(std::string("empty ")+kind+" model");
    return {*display->model,*display->texture,std::move(model),std::move(*png)};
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
}
