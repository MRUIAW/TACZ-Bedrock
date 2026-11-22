#include "pack/ParticleTranslation.h"

#include <cmath>

namespace tacz::pack {
namespace {

using Json = nlohmann::json;

Json const& field(Json const& value, std::string_view key) {
    static Json const missing;
    auto it = value.find(key);
    return it == value.end() ? missing : *it;
}

std::string_view text(Json const& value) {
    auto str = value.get_ptr<std::string const*>();
    return str ? std::string_view(*str) : std::string_view{};
}

std::string bedrockMaterial(std::string_view material) {
    if (material == "energy_swirl" || material == "add" || material == "particles_add") return "particles_add";
    if (material == "blend" || material == "particles_blend") return "particles_blend";
    if (material == "opaque" || material == "particles_opaque") return "particles_opaque";
    return "particles_alpha";
}

} // namespace

SmokeDirectionBasis computeSmokeDirectionBasis(glm::vec3 rawDir) {
    SmokeDirectionBasis result;
    if (!std::isfinite(rawDir.x) || !std::isfinite(rawDir.y) || !std::isfinite(rawDir.z)) return result;
    auto length = std::hypot(double(rawDir.x), double(rawDir.y), double(rawDir.z));
    if (length <= 1e-6f) return result;

    result.dir = glm::vec3(glm::dvec3(rawDir) / length);
    auto lateral = std::hypot(result.dir.x, result.dir.y);
    if (lateral > 1e-6f) result.u = {-result.dir.y / lateral, result.dir.x / lateral, 0.f};
    result.v = glm::cross(result.dir, result.u);
    result.valid = true;
    return result;
}

bool isParticleAssetId(ResourceId const& id) {
    if (!ResourceId::parse(id.toString()) || id.ns == "." || id.ns == "..") return false;
    std::string_view path = id.path;
    for (;;) {
        auto slash = path.find('/');
        auto segment = path.substr(0, slash);
        if (segment.empty() || segment == "." || segment == "..") return false;
        if (slash == std::string_view::npos) return true;
        path.remove_prefix(slash + 1);
    }
}

std::optional<TranslatedParticle> translateGunPackParticle(Json const& raw, std::string_view runtimePrefix) {
    auto const& effect = field(raw, "particle_effect");
    auto const& description = field(effect, "description");
    auto identifier = text(field(description, "identifier"));
    auto const& components = field(effect, "components");
    if (!ResourceId::parse(identifier) || !components.is_object()) return std::nullopt;

    auto const& render = field(description, "basic_render_parameters");
    TranslatedParticle out;
    out.identifier = identifier;
    out.bedrockMaterial = bedrockMaterial(text(field(render, "material")));
    auto const& texture = field(render, "texture");
    if (!texture.is_null()) {
        out.textureId = ResourceId::parse(text(texture));
        if (!out.textureId || !isParticleAssetId(*out.textureId)) return std::nullopt;
        // Particle effect texture names and TextureGroup keys omit the file extension.
        auto runtimeId = *out.textureId;
        if (runtimeId.path.ends_with(".png")) runtimeId.path.resize(runtimeId.path.size() - 4);
        if (!isParticleAssetId(runtimeId)) return std::nullopt;
        out.runtimeTexturePath = "textures/particle/tacz_runtime/" + std::string(runtimePrefix) + "/"
            + runtimeId.ns + "/" + runtimeId.path;
    }

    out.componentsJson = Json::object();
    for (auto const& [name, component] : components.items()) {
        if (!name.starts_with("sbm:")) out.componentsJson[name] = component;
    }
    return out;
}

} // namespace tacz::pack
