#include <doctest/doctest.h>

#include <array>
#include <cstdint>
#include <cstdlib>

#include "model/LabPbrConverter.h"

using namespace tacz::model;

TEST_CASE("LabPBR specular conversion rejects invalid dimensions and short buffers") {
    constexpr std::array<uint8_t, 4> pixel{200, 40, 32, 255};

    CHECK(convertLabPbrSpecularToMers(pixel, 0, 1).empty());
    CHECK(convertLabPbrSpecularToMers(pixel, 1, 0).empty());
    CHECK(convertLabPbrSpecularToMers(pixel, -1, 1).empty());
    CHECK(convertLabPbrSpecularToMers(pixel, 1, -1).empty());
    CHECK(convertLabPbrSpecularToMers(pixel, 2, 1).empty());
}

TEST_CASE("LabPBR specular conversion maps a dielectric pixel to MERS") {
    constexpr std::array<uint8_t, 4> pixel{200, 40, 32, 255};
    auto const mers = convertLabPbrSpecularToMers(pixel, 1, 1);

    REQUIRE(mers.size() == pixel.size());
    CHECK(mers[0] == 0);
    CHECK(mers[1] == 0);
    CHECK(mers[2] == 55);
    CHECK(mers[3] == 0);
}

TEST_CASE("LabPBR specular conversion maps metalness, emissivity, and subsurface scattering to MERS") {
    constexpr std::array<uint8_t, 4> pixel{255, 235, 255, 180};
    auto const mers = convertLabPbrSpecularToMers(pixel, 1, 1);

    REQUIRE(mers.size() == pixel.size());
    CHECK(mers[0] == 255);
    CHECK(mers[1] == 180);
    CHECK(mers[2] == 0);
    CHECK(mers[3] == 255);
}

TEST_CASE("LabPBR normal conversion rejects invalid dimensions and short buffers") {
    constexpr std::array<uint8_t, 4> pixel{128, 128, 255, 255};

    CHECK(convertLabPbrNormalToBedrock(pixel, 0, 1).empty());
    CHECK(convertLabPbrNormalToBedrock(pixel, 1, 0).empty());
    CHECK(convertLabPbrNormalToBedrock(pixel, -1, 1).empty());
    CHECK(convertLabPbrNormalToBedrock(pixel, 1, -1).empty());
    CHECK(convertLabPbrNormalToBedrock(pixel, 2, 1).empty());
}

TEST_CASE("LabPBR normal conversion preserves flat normals and replaces invalid XY") {
    constexpr std::array<uint8_t, 4> pixel{128, 128, 255, 255};
    auto const normal = convertLabPbrNormalToBedrock(pixel, 1, 1);

    REQUIRE(normal.size() == pixel.size());
    CHECK(normal[0] == 128);
    CHECK(normal[1] == 128);
    CHECK(normal[2] == 255);
    CHECK(normal[3] == 255);

    constexpr std::array<uint8_t, 4> invalidPixel{0, 0, 0, 255};
    CHECK(convertLabPbrNormalToBedrock(invalidPixel, 1, 1) == normal);
}

TEST_CASE("LabPBR normal conversion reconstructs Z and sets alpha for a tilted normal") {
    constexpr std::array<uint8_t, 4> pixel{255, 128, 200, 128};
    auto const normal = convertLabPbrNormalToBedrock(pixel, 1, 1);

    REQUIRE(normal.size() == pixel.size());
    CHECK(normal[0] == 255);
    CHECK(normal[1] == 128);
    CHECK(std::abs(static_cast<int>(normal[2]) - 128) <= 1);
    CHECK(normal[3] == 255);
}

TEST_CASE("LabPBR companion asset path appends a normal-map suffix") {
    CHECK(pbrCompanionAssetPath({"tacz", "gun/uv/hk416a5"}, "_n") ==
          "assets/tacz/textures/gun/uv/hk416a5_n.png");
}

TEST_CASE("LabPBR companion asset path replaces the existing PNG extension") {
    CHECK(pbrCompanionAssetPath({"tacz", "gun/uv/hk416a5.png"}, "_s") ==
          "assets/tacz/textures/gun/uv/hk416a5_s.png");
}
