#include <doctest/doctest.h>

#include <array>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <limits>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "model/ThirdPersonTransform.h"
#include "pack/AttachmentAssets.h"
#include "pack/GunPackLoader.h"
#include "pack/GunPackParser.h"

using namespace tacz;

namespace {

std::filesystem::path defaultPackPath() {
    return std::filesystem::path(TACZ_PROJECT_DIR)
        / "_reference/TACZ-1.2.0/src/main/resources/assets/tacz/custom/tacz_default_gun";
}

class AmmoDisplayPack final : public pack::PackSource {
public:
    std::string const& name() const override { return mName; }

    std::vector<std::string> list(std::string_view prefix) const override {
        std::vector<std::string> result;
        for (auto const& [path, text] : mFiles) {
            if (path.starts_with(prefix)) result.push_back(path);
        }
        return result;
    }

    std::optional<std::string> read(std::string_view path) const override {
        auto const it = mFiles.find(path);
        if (it == mFiles.end()) return std::nullopt;
        return it->second;
    }

private:
    std::string const mName = "Third-person ammo display fixtures";
    std::map<std::string, std::string, std::less<>> const mFiles{
        {"gunpack.meta.json", R"({"namespace":"fixture"})"},
        {"data/fixture/index/ammo/no_model.json", R"({"display":"fixture:no_model"})"},
        {"data/fixture/index/ammo/no_texture.json", R"({"display":"fixture:no_texture"})"},
        {"data/fixture/index/ammo/bad_scale.json", R"({"display":"fixture:bad_scale"})"},
        {"assets/fixture/display/ammo/no_model.json", R"({"texture":"tacz:ammo/uv/556x45","slot":"tacz:ammo/slot/556x45"})"},
        {"assets/fixture/display/ammo/no_texture.json", R"({"model":"tacz:ammo/556x45","slot":"tacz:ammo/slot/556x45"})"},
        {"assets/fixture/display/ammo/bad_scale.json", R"({
            "model": "tacz:ammo/556x45",
            "texture": "tacz:ammo/uv/556x45",
            "transform": {"scale": {"thirdperson": [0.4, "invalid", 0.4]}}
        })"},
    };
};

void checkFinitePlacement(glm::mat4 const& placement) {
    for (int column = 0; column < placement.length(); ++column) {
        for (int row = 0; row < placement[column].length(); ++row) {
            CAPTURE(column);
            CAPTURE(row);
            CHECK(std::isfinite(placement[column][row]));
        }
    }
}

void checkHandOrigin(model::GeoModel const& geo, glm::mat4 const& placement) {
    auto const hand = geo.find("thirdperson_hand");
    REQUIRE(hand >= 0);

    glm::mat4 restTransform(1.f);
    for (int bone : geo.path(hand)) {
        restTransform *= model::partTransform(geo.bones[bone]);
    }
    auto const restOrigin = restTransform * glm::vec4(0.f, 0.f, 0.f, 1.f);
    auto const inHandSpace = placement * restOrigin;
    CHECK(inHandSpace.x == doctest::Approx(0.f).epsilon(1e-5));
    CHECK(inHandSpace.y == doctest::Approx(0.f).epsilon(1e-5));
    CHECK(inHandSpace.z == doctest::Approx(0.f).epsilon(1e-5));
    CHECK(inHandSpace.w == doctest::Approx(1.f).epsilon(1e-5));
}

} // namespace

TEST_CASE("Third-person gun rendering requires a world pass without first-person or UI flags") {
    constexpr std::uint8_t firstPersonPass = 1 << 0;
    constexpr std::uint8_t worldPass = 1 << 1;
    constexpr std::uint8_t uiPass = 1 << 2;
    constexpr std::uint8_t inHand = 1 << 5;

    CHECK(model::isThirdPersonWorldPass(worldPass));
    CHECK(model::isThirdPersonWorldPass(worldPass | inHand));
    CHECK_FALSE(model::isThirdPersonWorldPass(firstPersonPass));
    CHECK_FALSE(model::isThirdPersonWorldPass(firstPersonPass | worldPass));
    CHECK_FALSE(model::isThirdPersonWorldPass(uiPass));
    CHECK_FALSE(model::isThirdPersonWorldPass(uiPass | worldPass));
    CHECK_FALSE(model::isThirdPersonWorldPass(0));
}

TEST_CASE("Third-person gun scale requires positive finite values on all axes") {
    constexpr glm::vec3 unitScale(1.f);
    constexpr std::array validScale{0.6f, 0.6f, 0.6f};
    CHECK(model::sanitizeTransformScale(std::nullopt) == unitScale);
    CHECK(model::sanitizeTransformScale(validScale) == glm::vec3(0.6f));

    for (auto invalid : {0.f, -0.6f, std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::infinity()}) {
        for (std::size_t axis = 0; axis < validScale.size(); ++axis) {
            CAPTURE(invalid);
            CAPTURE(axis);
            auto scale = validScale;
            scale[axis] = invalid;
            CHECK(model::sanitizeTransformScale(scale) == unitScale);
        }
    }
}

TEST_CASE("Matrix basis normalization preserves rotated axes, translation, and column w components") {
    constexpr glm::vec3 scale(0.375f, 0.5f, 0.25f);
    // This rotation permutes the axes exactly, so the basis lengths can use exact comparisons.
    glm::mat4 const rotation(
        {0.f, -1.f, 0.f, 0.f}, {0.f, 0.f, 1.f, 0.f}, {-1.f, 0.f, 0.f, 0.f}, {0.f, 0.f, 0.f, 1.f}
    );
    auto const translation = glm::translate(glm::mat4(1.f), {1.5f, -2.f, 0.75f});
    auto transform = translation * rotation * glm::scale(glm::mat4(1.f), scale);
    transform[0].w = 0.125f;
    transform[1].w = -0.25f;
    transform[2].w = 0.5f;

    CHECK(model::matrixBasisScale(transform) == scale);
    auto const normalized = model::normalizeMatrixBasisScale(transform);
    CHECK(model::matrixBasisScale(normalized) == glm::vec3(1.f));
    CHECK(normalized[3] == transform[3]);
    for (int column = 0; column < 3; ++column) {
        CAPTURE(column);
        CHECK(glm::vec3(normalized[column]) == glm::vec3(rotation[column]));
        CHECK(normalized[column].w == transform[column].w);
    }
}

TEST_CASE("Matrix basis normalization leaves zero, tiny, and NaN columns untouched") {
    for (auto length : {0.f, 5e-5f, 1e-4f, std::numeric_limits<float>::quiet_NaN()}) {
        CAPTURE(length);
        auto transform = glm::scale(glm::mat4(1.f), {2.f, 3.f, 4.f});
        transform[1] = {0.f, length, 0.f, 0.5f};

        auto const normalized = model::normalizeMatrixBasisScale(transform);
        CHECK(normalized[0] == glm::vec4(1.f, 0.f, 0.f, 0.f));
        CHECK(normalized[2] == glm::vec4(0.f, 0.f, 1.f, 0.f));
        CHECK(normalized[3] == transform[3]);
        CHECK(normalized[1].x == transform[1].x);
        CHECK(normalized[1].z == transform[1].z);
        CHECK(normalized[1].w == transform[1].w);
        if (std::isnan(length)) {
            CHECK(std::isnan(normalized[1].y));
        } else {
            CHECK(normalized[1].y == length);
        }
    }
}

TEST_CASE("Third-person attachment placement matches the hand basis") {
    auto const expected = glm::scale(glm::translate(glm::mat4(1.f), {0.f, 1.5f, 0.f}), {-1.f, -1.f, 1.f});
    auto const placement = model::thirdPersonAttachmentPlacement();
    CHECK(placement == model::thirdPersonHandBasis());
    CHECK(placement == expected);
}

TEST_CASE("Third-person positioning inverse is identity for an empty bone path") {
    CHECK(model::thirdPersonPositioningInverse({}, {}, {0.6f, 0.8f, 0.5f}) == glm::mat4(1.f));
}

TEST_CASE("Third-person placement maps a rotated child bone to the hand origin with non-uniform scale") {
    auto const geo = model::parseGeoModel(pack::parseJsonText(R"({
        "format_version": "1.12.0",
        "minecraft:geometry": [{
            "description": {"texture_width": 16, "texture_height": 16},
            "bones": [
                {"name": "root", "pivot": [5, 18, -3]},
                {"name": "thirdperson_hand", "parent": "root", "pivot": [10, 9, 8], "rotation": [24, -36, 57]}
            ]
        }]
    })"));
    constexpr std::array scale{0.6f, 0.8f, 0.5f};
    checkHandOrigin(geo, model::thirdPersonPlacement(geo, scale));
}

TEST_CASE("TACZ 1.2.0 HK416D display scales and third-person placement load from the gun pack") {
    std::vector<std::unique_ptr<pack::PackSource>> packs;
    packs.push_back(pack::openFolderPack(defaultPackPath()));
    pack::GunPackRegistry registry;
    registry.load(std::move(packs), [](auto const&) {}, [](auto const&) {});

    auto const* gun = registry.gun({"tacz", "hk416d"});
    REQUIRE(gun);
    REQUIRE(gun->index.display);
    auto const* display = registry.gunDisplay(*gun->index.display);
    REQUIRE(display);
    constexpr std::array expectedThirdPersonAndGround{0.6f, 0.6f, 0.6f};
    constexpr std::array expectedFixed{1.2f, 1.2f, 1.2f};
    CHECK(display->transformScale.thirdperson == expectedThirdPersonAndGround);
    CHECK(display->transformScale.ground == expectedThirdPersonAndGround);
    CHECK(display->transformScale.fixed == expectedFixed);

    REQUIRE(display->model);
    auto const geometry = registry.readFile(pack::assetPath(*display->model, "geo_models", ".json"));
    REQUIRE(geometry);
    auto const geo = model::parseGeoModel(pack::parseJsonText(*geometry));
    auto const placement = model::thirdPersonPlacement(geo, display->transformScale.thirdperson);
    checkFinitePlacement(placement);
    checkHandOrigin(geo, placement);
}

TEST_CASE("TACZ 1.2.0 556x45 ammo model assets load and align with the third-person hand") {
    std::vector<std::unique_ptr<pack::PackSource>> packs;
    packs.push_back(pack::openFolderPack(defaultPackPath()));
    pack::GunPackRegistry registry;
    registry.load(std::move(packs), [](auto const&) {}, [](auto const&) {});

    auto const assets = pack::loadAmmoModelAssets(registry, {"tacz", "556x45"});
    REQUIRE(assets);
    pack::ResourceId const expectedModel{"tacz", "ammo/556x45"};
    pack::ResourceId const expectedTexture{"tacz", "ammo/uv/556x45"};
    constexpr std::string_view pngSignature = "\x89PNG\r\n\x1a\n";
    constexpr std::array expectedScale{0.4f, 0.4f, 0.4f};
    CHECK(assets->modelId == expectedModel);
    CHECK(assets->textureId == expectedTexture);
    CHECK_FALSE(assets->model.bones.empty());
    CHECK(assets->png.starts_with(pngSignature));
    CHECK(assets->thirdPersonScale == expectedScale);

    auto const placement = model::thirdPersonPlacement(assets->model, assets->thirdPersonScale);
    checkFinitePlacement(placement);
    checkHandOrigin(assets->model, placement);
    CHECK(pack::loadAmmoModelAssets(registry, {"tacz", "unknown_ammo"}) == std::nullopt);
}

TEST_CASE("Third-person ammo model loading handles 2D displays and rejects malformed scale") {
    std::vector<std::unique_ptr<pack::PackSource>> packs;
    packs.push_back(pack::openFolderPack(defaultPackPath()));
    packs.push_back(std::make_unique<AmmoDisplayPack>());
    pack::GunPackRegistry registry;
    registry.load(std::move(packs), [](auto const&) {}, [](auto const&) {});

    for (auto name : {"no_model", "no_texture"}) {
        CAPTURE(name);
        pack::ResourceId const id{"fixture", name};
        auto const* entry = registry.ammo(id);
        REQUIRE(entry);
        REQUIRE(entry->index.display);
        CHECK(pack::loadAmmoModelAssets(registry, id) == std::nullopt);
    }

    pack::ResourceId const badScale{"fixture", "bad_scale"};
    auto const* entry = registry.ammo(badScale);
    REQUIRE(entry);
    REQUIRE(entry->index.display);
    CHECK_THROWS_AS(pack::loadAmmoModelAssets(registry, badScale), pack::ParseError);
}

TEST_CASE("Gun display leaves placement scales unset when transform or scale is absent") {
    for (auto json : {R"({})", R"({"transform": {}})"}) {
        CAPTURE(json);
        auto const display = pack::parseGunDisplay(pack::parseJsonText(json));
        CHECK_FALSE(display.transformScale.thirdperson);
        CHECK_FALSE(display.transformScale.ground);
        CHECK_FALSE(display.transformScale.fixed);
    }
}

TEST_CASE("Gun display rejects short and non-numeric transform scale arrays") {
    for (auto json : {
        R"({"transform": {"scale": {"thirdperson": [0.6, 0.6]}}})",
        R"({"transform": {"scale": {"thirdperson": ["0.6", 0.6, 0.6]}}})"
    }) {
        CAPTURE(json);
        CHECK_THROWS_AS(pack::parseGunDisplay(pack::parseJsonText(json)), pack::ParseError);
    }
}
