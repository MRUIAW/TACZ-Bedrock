#pragma once
#include "pack/GunPackLoader.h"
#include "model/AmmoVisual.h"
#include "model/GeoModel.h"

namespace tacz::pack {
struct AmmoVisualAssets {
    bool gunResolved=false,entityDeclared=false,particleDeclared=false;
    std::optional<ResourceId> model,texture;
    std::optional<model::ammo::ParticleConfig> particle;
};
AmmoVisualAssets ammoVisualAssets(GunPackRegistry const&,model::ammo::Message const&);
struct LoadedAmmoModel {
    std::vector<model::Vertex> vertices;
    std::string png;
};
LoadedAmmoModel loadAmmoModel(GunPackRegistry const&,AmmoVisualAssets const&);
} // namespace tacz::pack
