#include <doctest/doctest.h>

#include <cmath>
#include <cstdint>
#include <limits>
#include <vector>

#include <nlohmann/json.hpp>

#include "model/ScopeLens.h"

using namespace tacz::model;
using namespace tacz::model::scope;

TEST_CASE("ScopeLensConfig parsing uses Java defaults, clamps, hex tint, and vision modes") {
    {
        auto const cfg = parseScopeLensConfig(nlohmann::json::object());
        CHECK(cfg.distortion == doctest::Approx(0.05f));
        CHECK(cfg.aberration == doctest::Approx(0.007f));
        CHECK(cfg.edgeWidth == doctest::Approx(0.35f));
        CHECK(cfg.vignetteStrength == doctest::Approx(1.0f));
        CHECK(cfg.vignetteWidth == doctest::Approx(0.35f));
        CHECK(cfg.tintRgb == 0x70AEE8u);
        CHECK(cfg.tintStrength == doctest::Approx(0.2f));
        CHECK(cfg.visionMode == ScopeVisionMode::Normal);
        CHECK(cfg.visionGain == doctest::Approx(3.0f));
        CHECK(cfg.visionNoise == doctest::Approx(0.025f));
        CHECK(cfg.hasOverlay());
    }

    {
        nlohmann::json raw = {
            {"scope_lens",
             {
                 {"distortion", 5.0},
                 {"aberration", -1.0},
                 {"edge_width", 4.0},
                 {"vignette_strength", 2.5},
                 {"vignette_width", 0.0},
                 {"tint", "#1F2A3B"},
                 {"tint_strength", 0.5},
                 {"vision_mode", "NIGHT_VISION_GREEN"},
                 {"vision_gain", 99.0},
                 {"vision_noise", -0.5},
             }}
        };
        auto const cfg = parseScopeLensConfig(raw);
        CHECK(cfg.distortion == doctest::Approx(0.2f));
        CHECK(cfg.aberration == doctest::Approx(0.0f));
        CHECK(cfg.edgeWidth == doctest::Approx(2.0f));
        CHECK(cfg.vignetteStrength == doctest::Approx(1.0f));
        CHECK(cfg.vignetteWidth == doctest::Approx(0.0f));
        CHECK(cfg.tintRgb == 0x1F2A3Bu);
        CHECK(cfg.tintStrength == doctest::Approx(0.5f));
        CHECK(cfg.visionMode == ScopeVisionMode::NightVisionGreen);
        CHECK(cfg.visionGain == doctest::Approx(12.0f));
        CHECK(cfg.visionNoise == doctest::Approx(0.0f));
    }

    {
        nlohmann::json raw = {
            {"scope_lens",
             {
                 {"tint", "bad-hex"},
                 {"vignette_strength", 0.0},
                 {"tint_strength", 0.0},
                 {"vision_mode", "THERMAL_IRONBOW"},
             }}
        };
        auto const cfg = parseScopeLensConfig(raw);
        CHECK(cfg.tintRgb == 0xFFFFFFu);
        CHECK(cfg.visionMode == ScopeVisionMode::ThermalIronbow);
        CHECK(isThermalVisionMode(cfg.visionMode));
        CHECK_FALSE(cfg.hasOverlay());
    }

    CHECK(parseVisionMode("NIGHT_VISION_WHITE") == ScopeVisionMode::NightVisionWhite);
    CHECK(parseVisionMode("THERMAL_WHITE_HOT") == ScopeVisionMode::ThermalWhiteHot);
    CHECK(parseVisionMode("THERMAL_BLACK_HOT") == ScopeVisionMode::ThermalBlackHot);
    CHECK(parseVisionMode("UNKNOWN_MODE") == ScopeVisionMode::Normal);
}

TEST_CASE("buildScopeLensSlot builds circular and rectangular soft vignette + coating lens textures") {
    std::vector<Vertex> const ocularQuad = {
        Vertex{{-0.5f, -0.5f, 0.25f}, {0.f, 0.f}, {0.f, 0.f, 1.f}},
        Vertex{{0.5f, -0.5f, 0.25f}, {1.f, 0.f}, {0.f, 0.f, 1.f}},
        Vertex{{0.5f, 0.5f, 0.25f}, {1.f, 1.f}, {0.f, 0.f, 1.f}},
        Vertex{{-0.5f, 0.5f, 0.25f}, {0.f, 1.f}, {0.f, 0.f, 1.f}},
    };
    glm::vec3 const eyePos{0.f, 0.f, 2.f};

    SUBCASE("Circular alpha-masked ocular produces clear exterior, dark rim, smooth blue tint center") {
        constexpr int        W = 64, H = 64;
        std::vector<uint8_t> png(W * H * 4, 0);
        for (int y = 0; y < H; ++y) {
            for (int x = 0; x < W; ++x) {
                float const dx = (static_cast<float>(x) + 0.5f) - 32.0f;
                float const dy = (static_cast<float>(y) + 0.5f) - 32.0f;
                if (dx * dx + dy * dy <= 24.0f * 24.0f) {
                    size_t const idx = (static_cast<size_t>(y) * W + x) * 4;
                    png[idx + 0]     = 255;
                    png[idx + 1]     = 255;
                    png[idx + 2]     = 255;
                    png[idx + 3]     = 255;
                }
            }
        }
        ScopeLensConfig cfg; // defaults: #70AEE8, tintStrength=0.2, vignetteStrength=1.0, vignetteWidth=0.35
        auto const      slot = buildScopeLensSlot(ocularQuad, eyePos, png, W, H, cfg, 128);
        REQUIRE(slot.valid());
        CHECK(slot.size == 128);
        CHECK(slot.quad[0].normal.z > 0.99f);

        auto px = [&](int x, int y) {
            size_t const i = (static_cast<size_t>(y) * slot.size + x) * 4;
            return std::array<uint8_t, 4>{slot.rgba[i], slot.rgba[i + 1], slot.rgba[i + 2], slot.rgba[i + 3]};
        };

        // Corner outside circular alpha mask is completely transparent.
        auto const corner = px(4, 4);
        CHECK(corner[3] == 0);

        // Rim just inside circle radius (center = 64,64; circle radius in 124 inner = 24/64 * 124 = 46.5).
        auto const rim = px(64 + 44, 64);
        CHECK(rim[3] >= 180);
        CHECK(rim[0] < 40);

        // Center pixel has low tint alpha (~0.2 * 0.45 * 255 = 23) and blue-dominant tint RGB.
        auto const center = px(64, 64);
        CHECK(center[3] >= 18);
        CHECK(center[3] <= 30);
        CHECK(center[2] > center[0]);

        // Output UV bounds match [0, 1].
        for (auto const& v : slot.quad) {
            CHECK(v.uv.x >= 0.f);
            CHECK(v.uv.x <= 1.f);
            CHECK(v.uv.y >= 0.f);
            CHECK(v.uv.y <= 1.f);
        }
    }

    SUBCASE("Solid rectangular ocular has padding border, dark inner edge, clear center when tintStrength=0") {
        std::vector<uint8_t> const solidPng(16 * 16 * 4, 255);
        ScopeLensConfig            cfg;
        cfg.tintStrength     = 0.0f;
        cfg.vignetteStrength = 1.0f;
        cfg.vignetteWidth    = 0.35f;

        auto const slot = buildScopeLensSlot(ocularQuad, eyePos, solidPng, 16, 16, cfg, 128);
        REQUIRE(slot.valid());
        auto px = [&](int x, int y) {
            size_t const i = (static_cast<size_t>(y) * slot.size + x) * 4;
            return std::array<uint8_t, 4>{slot.rgba[i], slot.rgba[i + 1], slot.rgba[i + 2], slot.rgba[i + 3]};
        };

        CHECK(px(0, 64)[3] == 0);    // outer 2-texel padding is transparent
        CHECK(px(2, 64)[3] >= 150);  // edge right inside quad has strong vignette
        CHECK(px(64, 64)[3] <= 5);   // center has near-zero vignette and zero tint
    }

    SUBCASE("Night vision green mode tints interior green") {
        std::vector<uint8_t> const solidPng(8 * 8 * 4, 255);
        ScopeLensConfig            cfg;
        cfg.visionMode = ScopeVisionMode::NightVisionGreen;

        auto const slot = buildScopeLensSlot(ocularQuad, eyePos, solidPng, 8, 8, cfg, 64);
        REQUIRE(slot.valid());
        size_t const ci = (32u * 64u + 32u) * 4u;
        CHECK(slot.rgba[ci + 1] > slot.rgba[ci + 0]);
        CHECK(slot.rgba[ci + 1] > slot.rgba[ci + 2]);
        CHECK(slot.rgba[ci + 3] >= 40);
    }

    SUBCASE("Zero-effect config produces empty slot data") {
        std::vector<uint8_t> const solidPng(8 * 8 * 4, 255);
        ScopeLensConfig            cfg;
        cfg.vignetteStrength = 0.0f;
        cfg.tintStrength     = 0.0f;
        cfg.visionMode       = ScopeVisionMode::Normal;
        auto const slot      = buildScopeLensSlot(ocularQuad, eyePos, solidPng, 8, 8, cfg, 64);
        CHECK_FALSE(slot.valid());
    }

    SUBCASE("Part::Ring in front of ocular punches out occluded rim so vignette hugs visible aperture") {
        std::vector<uint8_t> const solidPng(8 * 8 * 4, 255);
        std::vector<Vertex>        ringQuads;
        auto addQuad = [&](float x0, float y0, float x1, float y1, float z) {
            ringQuads.push_back(Vertex{{x0, y0, z}, {0.f, 0.f}, {0.f, 0.f, 1.f}});
            ringQuads.push_back(Vertex{{x1, y0, z}, {1.f, 0.f}, {0.f, 0.f, 1.f}});
            ringQuads.push_back(Vertex{{x1, y1, z}, {1.f, 1.f}, {0.f, 0.f, 1.f}});
            ringQuads.push_back(Vertex{{x0, y1, z}, {0.f, 1.f}, {0.f, 0.f, 1.f}});
        };
        // 4 bars leaving a [-0.30, +0.30] opening in front of the [-0.50, +0.50] ocular quad.
        addQuad(-0.6f, 0.30f, 0.6f, 0.6f, 0.25f);
        addQuad(-0.6f, -0.6f, 0.6f, -0.30f, 0.25f);
        addQuad(-0.6f, -0.30f, -0.30f, 0.30f, 0.25f);
        addQuad(0.30f, -0.30f, 0.6f, 0.30f, 0.25f);

        ScopeLensConfig cfg; // defaults: #70AEE8, vignetteStrength=1, vignetteWidth=0.35
        auto const      slot = buildScopeLensSlot(ocularQuad, eyePos, solidPng, 8, 8, cfg, 128, ringQuads);
        REQUIRE(slot.valid());
        auto px = [&](int x, int y) {
            size_t const i = (static_cast<size_t>(y) * slot.size + x) * 4;
            return std::array<uint8_t, 4>{slot.rgba[i], slot.rgba[i + 1], slot.rgba[i + 2], slot.rgba[i + 3]};
        };

        // [-0.5, +0.5] maps to [2, 126]; 0.30 maps to 64 +/- 37.2 -> ~27..101.
        // Collar pixels inside ocular_scope behind the ring frame (x=12, y=64 and x=64, y=12)
        // are sealed with solid black vignette (NOT transparent 0) so sway/parallax never leaks sky.
        CHECK(px(12, 64)[3] >= 250);
        CHECK(px(12, 64)[0] <= 5);
        CHECK(px(64, 12)[3] >= 250);
        CHECK(px(64, 12)[2] <= 5);

        // Outer padding strictly outside ocular_scope stays transparent.
        CHECK(px(0, 64)[3] == 0);
        CHECK(px(64, 0)[3] == 0);

        // Just inside the visible ring aperture (~27, 64) has strong dark vignette.
        auto const rim = px(27, 64);
        CHECK(rim[3] >= 180);
        CHECK(rim[0] < 40);
        CHECK(px(29, 64)[3] >= 140);

        // Center (64, 64) retains smooth low blue tint.
        auto const center = px(64, 64);
        CHECK(center[3] >= 18);
        CHECK(center[3] <= 30);
        CHECK(center[2] > center[0]);

        // Ring geometry strictly behind nPlane (z < 0.25 - 0.05) is clipped away by n >= nPlane
        // half-space and does NOT punch out the aperture.
        std::vector<Vertex> const behindRing = {
            Vertex{{-0.4f, -0.4f, 0.15f}, {0.f, 0.f}, {0.f, 0.f, 1.f}},
            Vertex{{0.4f, -0.4f, 0.15f}, {1.f, 0.f}, {0.f, 0.f, 1.f}},
            Vertex{{0.4f, 0.4f, 0.15f}, {1.f, 1.f}, {0.f, 0.f, 1.f}},
            Vertex{{-0.4f, 0.4f, 0.15f}, {0.f, 1.f}, {0.f, 0.f, 1.f}},
        };
        auto const behindSlot = buildScopeLensSlot(ocularQuad, eyePos, solidPng, 8, 8, cfg, 64, behindRing);
        REQUIRE(behindSlot.valid());
        size_t const behindCenter = (32u * 64u + 32u) * 4u;
        CHECK(behindSlot.rgba[behindCenter + 3] <= 30);

        // Safety fallback: if a ring covers 100% of the ocular, keep unpunched ocular mask.
        std::vector<Vertex> const fullCoverRing = {
            Vertex{{-1.f, -1.f, 0.25f}, {0.f, 0.f}, {0.f, 0.f, 1.f}},
            Vertex{{1.f, -1.f, 0.25f}, {1.f, 0.f}, {0.f, 0.f, 1.f}},
            Vertex{{1.f, 1.f, 0.25f}, {1.f, 1.f}, {0.f, 0.f, 1.f}},
            Vertex{{-1.f, 1.f, 0.25f}, {0.f, 1.f}, {0.f, 0.f, 1.f}},
        };
        auto const fallbackSlot = buildScopeLensSlot(ocularQuad, eyePos, solidPng, 8, 8, cfg, 64, fullCoverRing);
        REQUIRE(fallbackSlot.valid());
        CHECK(fallbackSlot.rgba[(32u * 64u + 32u) * 4u + 3] >= 18);
    }
}
