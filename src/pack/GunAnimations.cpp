#include "pack/GunAnimations.h"

#include "model/GeoModel.h"
#include "pack/GunPackParser.h"

namespace tacz::pack {
namespace {

animation::GltfBoneInitialMap extractGltfBoneInitials(
    GunPackRegistry const& registry,
    GunDisplay const&      display,
    animation::LogFn const& warn
) {
    animation::GltfBoneInitialMap out;
    if (!display.model) return out;
    try {
        auto text = registry.readFile(assetPath(*display.model, "geo_models", ".json"), ResourceLookup::Direct);
        if (!text) return out;
        auto const geo = model::parseGeoModel(parseJsonText(*text));
        for (auto const& [name, idx] : geo.byName) {
            if (idx < 0 || static_cast<size_t>(idx) >= geo.bones.size()) continue;
            auto const& bone = geo.bones[static_cast<size_t>(idx)];
            animation::GltfBoneInitial init;
            // Match Java ModelTranslateListener::initialValue():
            // - root bone (parent < 0): (rawPivot.x / 16, -rawPivot.y / 16, rawPivot.z / 16)
            //   where GeoModel stored bone.pivot = (rawPivot.x, 24 - rawPivot.y, rawPivot.z)
            // - child bone (parent >= 0): (bone.pivot.x / 16, bone.pivot.y / 16, bone.pivot.z / 16)
            if (bone.parent < 0) {
                float const rawPivotY   = 24.0f - bone.pivot.y;
                init.recoverTranslation = {bone.pivot.x / 16.f, -rawPivotY / 16.f, bone.pivot.z / 16.f};
            } else {
                init.recoverTranslation = bone.pivot / 16.f;
            }
            init.initialRotation = bone.rotation;
            out.emplace(name, init);
        }
    } catch (std::exception const& e) {
        if (warn) warn("glTF model initials " + display.model->toString() + ": " + e.what());
    }
    return out;
}

} // namespace

animation::AnimationFile loadGunAnimations(
    GunPackRegistry const& registry,
    GunDisplay const& display,
    animation::LogFn const& warn
) {
    std::optional<animation::GltfBoneInitialMap> cachedInitials;
    auto load = [&](ResourceId const& id) {
        animation::AnimationFile result;
        try {
            // GunDisplayInstance.checkAnimation: Bedrock .animation.json takes precedence over .gltf.
            if (auto text = registry.readFile(assetPath(id, "animations", ".animation.json"), ResourceLookup::Direct)) {
                result = animation::parseAnimationFile(parseJsonText(*text), warn);
                return result;
            }
            auto const gltfPath = assetPath(id, "animations", ".gltf");
            if (auto gltfText = registry.readFile(gltfPath, ResourceLookup::Direct)) {
                if (!cachedInitials) {
                    cachedInitials = extractGltfBoneInitials(registry, display, warn);
                }
                auto const slash = gltfPath.rfind('/');
                std::string const baseDir = slash == std::string::npos ? std::string{} : gltfPath.substr(0, slash + 1);
                auto bufferLoader = [&](std::string const& uri) -> std::optional<std::string> {
                    return registry.readFile(baseDir + uri, ResourceLookup::Direct);
                };
                result = animation::parseGltfAnimationFile(parseJsonText(*gltfText), *cachedInitials, warn, bufferLoader);
                return result;
            }
            throw ParseError("file not found");
        } catch (std::exception const& e) {
            if (warn) warn("Animation " + id.toString() + ": " + e.what());
        }
        return result;
    };
    if (!display.animation) return {};
    auto result = load(*display.animation);
    std::optional<ResourceId> fallback = display.defaultAnimation;
    if (!fallback && (display.useDefaultAnimation == "rifle" || display.useDefaultAnimation == "pistol")) {
        fallback = ResourceId{"tacz", display.useDefaultAnimation + "_default"};
    }
    if (fallback) result.merge(load(*fallback)); // existing names win, as providePrototypeIfAbsent
    return result;
}

} // namespace tacz::pack
