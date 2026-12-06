#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace tacz::api::client::animation::gltf {

// Mirrors com.tacz.guns.api.client.animation.gltf.AnimationModel.Interpolation.
// Same order as Java: STEP, LINEAR, SPLINE. CUBICSPLINE (the glTF name) is an alias of SPLINE.
enum class GltfInterpolation : uint8_t {
    STEP        = 0,
    LINEAR      = 1,
    SPLINE      = 2,
    CUBICSPLINE = SPLINE
};

// Mirrors com.tacz.guns.api.client.animation.gltf.accessor.AccessorModel (simplified value view).
struct AccessorModel {
    std::string        type; // "SCALAR", "VEC3", "VEC4"
    int                count = 0;
    std::vector<float> data;
};

// Mirrors com.tacz.guns.api.client.animation.gltf.AnimationModel.Sampler.
struct SamplerModel {
    AccessorModel     input;
    AccessorModel     output;
    GltfInterpolation interpolation = GltfInterpolation::LINEAR;
};

// Mirrors com.tacz.guns.api.client.animation.gltf.NodeModel.
struct NodeModel {
    std::string          name;
    std::array<float, 3> translation = {0.0f, 0.0f, 0.0f};
    std::array<float, 4> rotation    = {0.0f, 0.0f, 0.0f, 1.0f};
    std::array<float, 3> scale       = {1.0f, 1.0f, 1.0f};
};

// Mirrors com.tacz.guns.api.client.animation.gltf.AnimationModel.Channel.
struct ChannelModel {
    std::string  targetNodeName;
    std::string  path; // "translation", "rotation", "scale"
    SamplerModel sampler;
};

// Mirrors com.tacz.guns.api.client.animation.gltf.AnimationModel.
struct AnimationModel {
    std::string               name;
    std::vector<ChannelModel> channels;
};

} // namespace tacz::api::client::animation::gltf
