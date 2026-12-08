#include <doctest/doctest.h>

#include <chrono>
#include <cmath>
#include <filesystem>
#include <iostream>
#include <numbers>

#include <glm/gtc/matrix_transform.hpp>

#include "model/Animation.h"
#include "model/AnimationController.h"
#include "model/GeoModel.h"
#include "model/GunModelRules.h"
#include "pack/GunAnimations.h"
#include "pack/GunPackParser.h"

using namespace tacz;

namespace {
animation::Channel channel(char const* text, char const* type = "scale") {
    auto json = nlohmann::json{{"animations", {{"test", {{"bones", {{"root", {{type, pack::parseJsonText(text)}}}}}}}}}};
    return animation::parseAnimationFile(json).at("test").channels.at(0);
}
bool near(glm::vec3 a, glm::vec3 b) { return glm::all(glm::lessThan(glm::abs(a - b), glm::vec3{1e-5f})); }

class AnimationSource final : public pack::PackSource {
public:
    std::string label = "animation fixture";
    std::map<std::string, std::string> files;
    std::string const& name() const override { return label; }
    std::vector<std::string> list(std::string_view prefix) const override {
        std::vector<std::string> result;
        for (auto const& [path, text] : files) if (path.starts_with(prefix)) result.push_back(path);
        return result;
    }
    std::optional<std::string> read(std::string_view path) const override {
        auto it = files.find(std::string(path));
        return it == files.end() ? std::nullopt : std::optional{it->second};
    }
};
}

TEST_CASE("Animation: linear interpolation and clamped channel endpoints") {
    auto c = channel(R"({"0": [0, 10, 20], "2": [4, 20, 40]})");
    CHECK(near(c.evaluate(-1), {0, 10, 20}));
    CHECK(near(c.evaluate(0.5f), {1, 12.5f, 25}));
    CHECK(near(c.evaluate(2), {4, 20, 40}));
    CHECK(near(c.evaluate(3), {4, 20, 40}));
}

TEST_CASE("Animation: CustomInterpolator linear uses outgoing post and incoming pre") {
    auto c = channel(R"({"0": {"pre": [0,0,0], "post": [10,10,10]},
                          "1": {"pre": [20,20,20], "post": [30,30,30]}, "2": [40,40,40]})");
    CHECK(c.evaluate(-1).x == doctest::Approx(10));
    CHECK(c.evaluate(0).x == doctest::Approx(10));
    CHECK(c.evaluate(0.5f).x == doctest::Approx(15));
    CHECK(c.evaluate(0.999f).x == doctest::Approx(19.99));
    CHECK(c.evaluate(1).x == doctest::Approx(30));
    CHECK(c.evaluate(1.5f).x == doctest::Approx(35));
    auto last = channel(R"({"0": [0,0,0], "1": {"pre": [20,20,20], "post": [30,30,30]}})");
    CHECK(last.evaluate(1).x == doctest::Approx(30));
    CHECK(last.evaluate(2).x == doctest::Approx(30));
}

TEST_CASE("Animation: singleton pre/post and pre-only/post-only") {
    auto c = channel(R"({"0": {"pre": [1,2,3], "post": [4,5,6]}})");
    CHECK(near(c.evaluate(0), {1,2,3}));
    CHECK(near(c.evaluate(0.01f), {4,5,6}));
    CHECK(near(channel(R"({"0": {"pre": [1,2,3]}})").evaluate(10), {1,2,3}));
    CHECK(near(channel(R"({"0": {"post": [4,5,6]}})").evaluate(-1), {4,5,6}));
}

TEST_CASE("Animation: TACZ splineCurve hand-computed values and duplicated neighbours") {
    auto c = channel(R"({"0": [0,0,0], "1": {"post": [10,10,10], "lerp_mode": "catmullrom"},
                          "2": [20,20,20], "3": [40,40,40]})");
    // h1=h2=.5, h3=.125, h4=-.125, v0=10, v1=15 => 14.375.
    CHECK(c.evaluate(1.5f).x == doctest::Approx(14.375));
    // Either endpoint's mode selects spline; first neighbour is duplicated: v0=5, v1=10.
    CHECK(c.evaluate(0.5f).x == doctest::Approx(4.375));
    CHECK(c.evaluate(3).x == doctest::Approx(40));
    CHECK(c.evaluate(10).x == doctest::Approx(40));
    auto tail = channel(R"({"0": [0,0,0], "1": {"post": [10,10,10], "lerp_mode": "catmullrom"}})");
    CHECK(tail.evaluate(0.5f).x == doctest::Approx(5));
}

TEST_CASE("Animation: Catmull-Rom intentionally uses from pre and previous post") {
    auto c = channel(R"({"0": {"pre": [0,0,0], "post": [8,8,8]},
      "1": {"pre": [10,10,10], "post": [100,100,100], "lerp_mode": "catmullrom"},
      "2": {"pre": [20,20,20], "post": [200,200,200]}, "3": [40,40,40]})");
    // .5*10+.5*20+.125*(20-8)/2-.125*(40-10)/2 = 13.875, NOT outgoing 100.
    CHECK(c.evaluate(1.5f).x == doctest::Approx(13.875));
    auto last = channel(R"({"0": [0,0,0], "1": {"pre": [20,20,20], "post": [30,30,30], "lerp_mode": "catmullrom"}})");
    CHECK(last.evaluate(1).x == doctest::Approx(20));
    CHECK(last.evaluate(2).x == doctest::Approx(20));
}

TEST_CASE("Animation: units and coordinate conversion match Animations and listeners") {
    CHECK(near(channel("[16,32,-48]", "position").evaluate(0), {1,2,-3}));
    CHECK(near(channel("[90,-180,45]", "rotation").evaluate(0), {std::numbers::pi_v<float>/2, -std::numbers::pi_v<float>, std::numbers::pi_v<float>/4}));
    model::Bone bone;
    bone.pivot = {16,32,48};
    animation::BonePose pose;
    pose.translation = {1,2,-3};
    CHECK(near(glm::vec3(model::partTransform(bone, &pose) * glm::vec4{0,0,0,1}), {2,0,0}));
}

TEST_CASE("Animation: scalar scale and Molang handling") {
    CHECK(near(channel("1.5").evaluate(0), {1.5f,1.5f,1.5f}));
    int logs = 0;
    auto file = animation::parseAnimationFile(pack::parseJsonText(R"({"animations":{"a":{"bones":{
      "x":{"position":"query.anim_time", "rotation":["query.anim_time",90,0], "scale":1}
    }}}})"), [&](auto const&) { ++logs; });
    CHECK(logs == 2);
    CHECK(file.at("a").channels.size() == 2);
    animation::Pose pose;
    animation::evaluate(file.at("a"), 0, pose);
    CHECK_FALSE(pose.at("x").translation.has_value());
    CHECK(pose.at("x").rotation->x == 0);
    CHECK(pose.at("x").rotation->y == doctest::Approx(std::numbers::pi / 2));
}

TEST_CASE("Animation: loop hold stop use strict end boundary and zero length loops") {
    animation::Animation a;
    a.duration = 2;
    using enum animation::PlayType;
    CHECK(animation::playbackTime(a, 2, Loop) == 2.f);
    CHECK(animation::playbackTime(a, 2.5, Loop) == 0.5f);
    CHECK(animation::playbackTime(a, 7, Loop) == 1.f);
    CHECK(animation::playbackTime(a, 2, Hold) == 2.f);
    CHECK(animation::playbackTime(a, 3, Hold) == 2.f);
    CHECK(animation::playbackTime(a, 2, Stop) == 2.f);
    CHECK_FALSE(animation::playbackTime(a, 2.00001, Stop));
    a.duration = 0;
    CHECK(animation::playbackTime(a, 100, Loop) == 0.f);
    REQUIRE(animation::playbackTime(a, 100, Hold));
    CHECK(*animation::playbackTime(a, 100, Hold) > 0.f); // Runner.hold sentinel: end + 1 ns
    CHECK_FALSE(animation::playbackTime(a, 0.001, Stop));
}

TEST_CASE("Animation: holding a zero-length pre/post channel uses its post") {
    animation::Animation a;
    a.channels.push_back(channel(R"({"0":{"pre":[1,1,1],"post":[2,2,2]}})"));
    auto time = animation::playbackTime(a, 1, animation::PlayType::Hold);
    REQUIRE(time);
    CHECK(a.channels[0].evaluate(*time).x == doctest::Approx(2));
}

TEST_CASE("Animation: file loop metadata and duration follow TACZ maxEndTime not animation_length") {
    auto file = animation::parseAnimationFile(pack::parseJsonText(R"({"animations":{
      "loop":{"loop":true, "animation_length":99, "bones":{"root":{"scale":{"0":[1,1,1],"2":[2,2,2]}}}},
      "hold":{"loop":"hold_on_last_frame", "sound_effects":{"3":{"effect":"tacz:test"}}},
      "stop":{"loop":false}, "absent":{},
      "particles":{"bones":{"root":{"scale":{"0":[1,1,1],"1":[2,2,2]}}}, "particle_effects":{"2.5":{"effect":"tacz:smoke"}}}
    }})"));
    CHECK(file.at("particles").duration == 2.5f); // ObjectAnimation.setParticleChannel
    CHECK(file.at("loop").playType == animation::PlayType::Loop);
    CHECK(file.at("loop").duration == 2);
    CHECK(file.at("hold").playType == animation::PlayType::Hold);
    CHECK(file.at("hold").duration == 3);
    CHECK(file.at("stop").playType == animation::PlayType::Stop);
    CHECK(file.at("absent").playType == animation::PlayType::Stop);
}

TEST_CASE("Animation: controller reports each runner's own values with its blend and transition flags") {
    auto file = animation::parseAnimationFile(pack::parseJsonText(R"({"animations":{
      "a":{"loop":true, "bones":{"root":{"position":{"0":[16,0,0],"1":[16,0,0]}}}},
      "b":{"loop":true, "bones":{"root":{"position":{"0":[32,0,0],"1":[32,0,0]}}, "arm":{"scale":[2,2,2]}}}
    }})"));
    animation::Controller controller(file);
    int line   = controller.addTrackLine();
    int first  = controller.assignNewTrack(line);
    int second = controller.assignNewTrack(line);
    controller.setTime(0);
    controller.runAnimation("a", first, false, animation::PlayType::Loop, 0);
    controller.runAnimation("b", second, true, animation::PlayType::Loop, 0);
    struct Push { animation::Pose values; bool blend, transition; };
    std::vector<Push> pushes;
    auto record = [&](animation::Pose const& values, bool blend, bool transition) { pushes.push_back({values, blend, transition}); };
    controller.update(0.25, record);
    REQUIRE(pushes.size() == 2);
    CHECK_FALSE(pushes[0].blend);
    CHECK(pushes[0].values.at("root").translation->x == doctest::Approx(1.f));
    CHECK(pushes[1].blend);
    CHECK(pushes[1].values.at("root").translation->x == doctest::Approx(2.f));
    CHECK(pushes[1].values.at("arm").scale->x == doctest::Approx(2.f));
    // A transition: the old runner pushes the blended channels flagged as transition values, and the
    // target pushes only what the transition does not cover.
    pushes.clear();
    controller.setTime(0.25);
    controller.runAnimation("b", first, false, animation::PlayType::Loop, 1.0f);
    controller.update(0.5, record);
    REQUIRE(pushes.size() == 3);
    CHECK(pushes[0].transition);
    CHECK(pushes[0].values.contains("root"));
    CHECK_FALSE(pushes[1].transition);
    CHECK_FALSE(pushes[1].values.at("root").translation.has_value());
    CHECK(pushes[1].values.at("arm").scale.has_value());
}

TEST_CASE("Animation: additive tracks keep missing channels and multiply scale") {
    auto file = animation::parseAnimationFile(pack::parseJsonText(R"({"animations":{
      "idle":{"bones":{"root":{"position":[16,32,48],"rotation":[1,2,3],"scale":[2,3,4]}}},
      "kick":{"bones":{"root":{"position":[16,0,0],"rotation":[2,0,0],"scale":[2,2,2]},"bolt":{"position":[0,0,16]}}}
    }})"));
    animation::Pose pose;
    animation::evaluate(file.at("idle"), 0, pose);
    animation::evaluate(file.at("kick"), 0, pose, true);
    CHECK(near(*pose.at("root").translation, {2,2,3}));
    CHECK(near(*pose.at("root").scale, {4,6,8}));
    CHECK(pose.at("root").rotation->x == doctest::Approx(3 * std::numbers::pi / 180));
    CHECK(near(*pose.at("bolt").translation, {0,0,1}));
}

TEST_CASE("Animation: rest pose regression and additional rotation order") {
    model::Bone bone;
    bone.pivot = {1,2,3};
    bone.rotation = {0.3f, 0.6f, 0.9f};
    animation::BonePose identity;
    identity.translation = {0,0,0};
    identity.rotation = {0,0,0};
    identity.scale = {1,1,1};
    auto rest = model::partTransform(bone);
    auto m = model::partTransform(bone, &identity);
    for (int c = 0; c < 4; ++c) for (int r = 0; r < 4; ++r) CHECK(m[c][r] == doctest::Approx(rest[c][r]));
    identity.rotation = {0.4f, -0.2f, 0.1f};
    auto expected = glm::rotate(glm::rotate(glm::rotate(rest, .1f, {0,0,1}), -.2f, {0,1,0}), .4f, {1,0,0});
    m = model::partTransform(bone, &identity);
    for (int c = 0; c < 4; ++c) for (int r = 0; r < 4; ++r) CHECK(m[c][r] == doctest::Approx(expected[c][r]));
}

TEST_CASE("Animation: additive Euler blending canonicalises the preceding quaternion") {
    auto file = animation::parseAnimationFile(pack::parseJsonText(R"({"animations":{
      "idle":{"bones":{"root":{"rotation":[0,0,370]}}},
      "kick":{"bones":{"root":{"rotation":[0,0,20]}}}
    }})"));
    animation::Pose pose;
    animation::evaluate(file.at("idle"), 0, pose);
    animation::evaluate(file.at("kick"), 0, pose, true);
    CHECK(pose.at("root").rotation->z == doctest::Approx(30 * std::numbers::pi / 180));
}

TEST_CASE("Animation: explicit defaults take precedence over legacy defaults and only fill missing names") {
    auto source = std::make_unique<AnimationSource>();
    source->files = {
        {"gunpack.meta.json", R"({"namespace":"test"})"},
        {"assets/test/animations/main.animation.json", R"({/* comment */ "animations":{"draw":{"bones":{"root":{"scale":2}}}}})"},
        {"assets/test/animations/fallback.animation.json", R"({"animations":{"draw":{"bones":{"root":{"scale":3}}},"inspect":{}}})"},
        {"assets/tacz/animations/rifle_default.animation.json", R"({"animations":{"idle":{}}})"}
    };
    std::vector<std::unique_ptr<pack::PackSource>> sources;
    sources.push_back(std::move(source));
    pack::GunPackRegistry registry;
    registry.load(std::move(sources), [](auto const&) {}, [](auto const&) {});
    auto display = pack::parseGunDisplay(pack::parseJsonText(R"({
      "animation":"test:main", "default_animation":"test:fallback", "use_default_animation":"rifle"
    })"));
    auto clips = pack::loadGunAnimations(registry, display);
    CHECK(clips.contains("inspect"));
    CHECK_FALSE(clips.contains("idle"));
    CHECK(clips.at("draw").channels[0].evaluate(0).x == 2);
    display.defaultAnimation.reset();
    clips = pack::loadGunAnimations(registry, display);
    CHECK(clips.contains("idle"));
    CHECK_FALSE(clips.contains("inspect"));
    display.animation.reset();
    CHECK(pack::loadGunAnimations(registry, display).empty()); // GunDisplayInstance's no-animation branch
}

TEST_CASE("Animation: parses glTF 2.0 animations with model initial-value inversion and SLERP") {
    // Build a minimal glTF 2.0 binary buffer:
    // times: [0.0f, 1.0f] (8 bytes, offset 0)
    // root translation at rest pivot (16, 32, 48) -> glTF (-1, 2, 3) at t=0, (-2, 3, 4) at t=1 (24 bytes, offset 8)
    // root rotation: identity (0,0,0,1) at t=0, 90deg Z (0,0,sin45,cos45) at t=1 (32 bytes, offset 32)
    std::vector<float> floats{
        0.f, 1.f,
        -1.f, 2.f, 3.f,   -2.f, 3.f, 4.f,
        0.f, 0.f, 0.f, 1.f,   0.f, 0.f, 0.70710678f, 0.70710678f,
    };
    auto const* raw = reinterpret_cast<uint8_t const*>(floats.data());
    size_t const len = floats.size() * sizeof(float);
    static constexpr char kB64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string b64;
    for (size_t i = 0; i < len; i += 3) {
        uint32_t const v = (uint32_t(raw[i]) << 16)
                         | (i + 1 < len ? uint32_t(raw[i + 1]) << 8 : 0u)
                         | (i + 2 < len ? uint32_t(raw[i + 2]) : 0u);
        b64.push_back(kB64[(v >> 18) & 63]);
        b64.push_back(kB64[(v >> 12) & 63]);
        b64.push_back(i + 1 < len ? kB64[(v >> 6) & 63] : '=');
        b64.push_back(i + 2 < len ? kB64[v & 63] : '=');
    }
    nlohmann::json gltf = {
        {"asset", {{"version", "2.0"}}},
        {"buffers", {{{"uri", "data:application/octet-stream;base64," + b64}, {"byteLength", len}}}},
        {"bufferViews", {
            {{"buffer", 0}, {"byteOffset", 0}, {"byteLength", 8}},
            {{"buffer", 0}, {"byteOffset", 8}, {"byteLength", 24}},
            {{"buffer", 0}, {"byteOffset", 32}, {"byteLength", 32}},
        }},
        {"accessors", {
            {{"bufferView", 0}, {"componentType", 5126}, {"count", 2}, {"type", "SCALAR"}},
            {{"bufferView", 1}, {"componentType", 5126}, {"count", 2}, {"type", "VEC3"}},
            {{"bufferView", 2}, {"componentType", 5126}, {"count", 2}, {"type", "VEC4"}},
        }},
        {"nodes", {{{"name", "root"}}, {{"name", "cube"}}}},
        {"animations", {{
            {"name", "draw"},
            {"samplers", {
                {{"input", 0}, {"output", 1}, {"interpolation", "LINEAR"}},
                {{"input", 0}, {"output", 2}, {"interpolation", "LINEAR"}},
            }},
            {"channels", {
                {{"sampler", 0}, {"target", {{"node", 0}, {"path", "translation"}}}},
                {{"sampler", 1}, {"target", {{"node", 0}, {"path", "rotation"}}}},
                {{"sampler", 0}, {"target", {{"node", 1}, {"path", "translation"}}}},
            }},
        }}},
    };

    auto source = std::make_unique<AnimationSource>();
    source->files = {
        {"gunpack.meta.json", R"({"namespace":"test"})"},
        {"assets/test/geo_models/gun_geo.json", R"({"format_version":"1.12.0","minecraft:geometry":[{"description":{"identifier":"geometry.gun","texture_width":16,"texture_height":16},"bones":[{"name":"root","pivot":[16,32,48]}]}]})"},
        {"assets/test/animations/gun.gltf", gltf.dump()},
        {"assets/tacz/animations/pistol_default.animation.json", R"({"animations":{"static_idle":{}}})"},
    };
    std::vector<std::unique_ptr<pack::PackSource>> sources;
    sources.push_back(std::move(source));
    pack::GunPackRegistry registry;
    registry.load(std::move(sources), [](auto const&) {}, [](auto const&) {});
    auto display = pack::parseGunDisplay(pack::parseJsonText(R"({
      "model":"test:gun_geo", "animation":"test:gun", "use_default_animation":"pistol"
    })"));
    auto clips = pack::loadGunAnimations(registry, display);
    REQUIRE(clips.contains("draw"));
    REQUIRE(clips.contains("static_idle"));
    CHECK(clips.at("draw").channels.size() == 2); // non-model "cube" node skipped

    animation::Pose pose0, poseMid, pose1;
    animation::evaluate(clips.at("draw"), 0.f, pose0);
    animation::evaluate(clips.at("draw"), 0.5f, poseMid);
    animation::evaluate(clips.at("draw"), 1.f, pose1);
    REQUIRE(pose0.at("root").translation.has_value());
    CHECK(near(*pose0.at("root").translation, {0.f, 0.f, 0.f}));
    CHECK(near(*pose1.at("root").translation, {1.f, 1.f, 1.f}));
    REQUIRE(poseMid.at("root").rotation.has_value());
    CHECK(poseMid.at("root").rotation->z == doctest::Approx(static_cast<float>(std::numbers::pi * 0.25)));
    CHECK(pose1.at("root").rotation->z == doctest::Approx(static_cast<float>(std::numbers::pi * 0.5)));
}


#ifdef TACZ_DEFAULT_PACK_DIR
TEST_CASE("Animation: real AK47 pack parses, evaluates and bakes finite vertices") {
    std::vector<std::unique_ptr<pack::PackSource>> sources;
    sources.push_back(pack::openFolderPack(std::filesystem::u8path(TACZ_DEFAULT_PACK_DIR)));
    pack::GunPackRegistry registry;
    registry.load(std::move(sources), [](auto const&) {}, [](auto const&) {});
    auto display = registry.gunDisplay(*pack::ResourceId::parse("tacz:ak47_display"));
    REQUIRE(display);
    auto clips = pack::loadGunAnimations(registry, *display);
    for (auto name : {"static_idle", "draw", "shoot", "reload_tactical", "reload_empty", "inspect"}) CHECK(clips.contains(name));
    REQUIRE(clips.contains("shoot"));
    CHECK(clips.at("shoot").duration == doctest::Approx(0.8333)); // metadata says .7667!
    CHECK(clips.at("shoot").playType == animation::PlayType::Loop);
    auto text = registry.readFile(pack::assetPath(*display->model, "geo_models", ".json"));
    REQUIRE(text);
    auto geo = model::parseGeoModel(pack::parseJsonText(*text));
    auto visit = [](model::Bone const& b, model::Bone const* p) { return model::gunVisibility(b, p, {}); };
    auto rest = model::bake(geo, visit);
    auto empty = model::bake(geo, visit, {});
    REQUIRE(rest.size() == empty.size());
    for (size_t i = 0; i < rest.size(); ++i) {
        CHECK(near(rest[i].pos, empty[i].pos));
        CHECK(near(rest[i].normal, empty[i].normal));
    }
    for (auto const& [name, clip] : clips) {
        for (int i = 0; i <= 4; ++i) {
            animation::Pose pose;
            animation::evaluate(clip, clip.duration * i / 4, pose);
            auto vertices = model::bake(geo, visit, pose);
            REQUIRE(vertices.size() == rest.size());
            for (auto const& v : vertices) {
                if (!std::isfinite(v.pos.x) || !std::isfinite(v.pos.y) || !std::isfinite(v.pos.z)
                    || !std::isfinite(v.normal.x) || !std::isfinite(v.normal.y) || !std::isfinite(v.normal.z)) {
                    FAIL_CHECK("Non-finite AK47 vertex in " << name);
                    break;
                }
            }
        }
    }
    // Repeatable game-independent CPU measurement; the renderer separately measures uploads.
    size_t vertexCount = 0;
    auto start = std::chrono::steady_clock::now();
    for (int frame = 0; frame < 600; ++frame) {
        animation::Pose pose;
        animation::evaluate(clips.at("static_idle"), 0, pose);
        animation::evaluate(clips.at("shoot"), (frame % 50) / 60.f, pose, true);
        vertexCount += model::bake(geo, visit, pose).size();
    }
    double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
    CHECK(vertexCount == rest.size() * 600);
    std::cout << "[anim benchmark] AK47 evaluate+bake: " << ms / 600 << " ms/frame, " << rest.size() << " vertices (no GPU upload)\n";
}
#endif
