#include <doctest/doctest.h>

#include <array>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "model/ThirdPersonTransform.h"
#include "pack/GunPackLoader.h"
#include "pack/GunPackParser.h"

using namespace tacz;

namespace {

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
    auto const root = std::filesystem::path(TACZ_PROJECT_DIR)
        / "_reference/TACZ-1.2.0/src/main/resources/assets/tacz/custom/tacz_default_gun";
    std::vector<std::unique_ptr<pack::PackSource>> packs;
    packs.push_back(pack::openFolderPack(root));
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
    for (int column = 0; column < placement.length(); ++column) {
        for (int row = 0; row < placement[column].length(); ++row) {
            CAPTURE(column);
            CAPTURE(row);
            CHECK(std::isfinite(placement[column][row]));
        }
    }
    checkHandOrigin(geo, placement);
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
