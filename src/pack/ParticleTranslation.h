#pragma once

#include <optional>
#include <string>
#include <string_view>

#include <nlohmann/json.hpp>

#include "pack/ResourceId.h"

namespace tacz::pack {

struct TranslatedParticle {
    std::string identifier;
    std::string bedrockMaterial;
    std::optional<ResourceId> textureId;
    std::string runtimeTexturePath;
    nlohmann::json componentsJson;
};

std::optional<TranslatedParticle> translateGunPackParticle(nlohmann::json const& raw, std::string_view runtimePrefix);

// ResourceId accepts dots and slashes. Pack files need nonempty relative path segments.
bool isParticleAssetId(ResourceId const& id);

} // namespace tacz::pack
