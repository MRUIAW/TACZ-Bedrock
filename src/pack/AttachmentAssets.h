#pragma once
#include <array>
#include <optional>
#include "pack/GunPackLoader.h"
#include "model/GeoModel.h"
#include "gun/InstalledAttachments.h"

namespace tacz::pack {
using RenderAttachments=std::array<std::optional<ResourceId>,gun::RenderAttachmentSlots>;
RenderAttachments resolveRenderAttachments(GunPackRegistry const&,gun::InstalledAttachments const&);
struct AttachmentAssets {
    ResourceId modelId,textureId;
    model::GeoModel model;
    std::string png;
};
struct SlotAdapterAssets {
    ResourceId modelId,textureId;
    model::GeoModel model;
    std::string png;
    std::optional<std::array<float, 3>> mountOffset;
};
struct AmmoModelAssets {
    ResourceId modelId, textureId;
    model::GeoModel model;
    std::string png;
    std::optional<std::array<float, 3>> thirdPersonScale;
    std::optional<std::array<float, 3>> groundScale;
    std::optional<std::array<float, 3>> fixedScale;
};
// Missing fields/files and invalid geometry throw to the resource-scoped negative cache.
AttachmentAssets loadAttachmentAssets(GunPackRegistry const&,ResourceId const&);
SlotAdapterAssets loadSlotAdapterAssets(GunPackRegistry const&,ResourceId const&);
// Returns nullopt when model or texture is undeclared. Malformed assets throw ParseError.
std::optional<AmmoModelAssets> loadAmmoModelAssets(GunPackRegistry const&, ResourceId const&);
}
