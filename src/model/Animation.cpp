#include "model/Animation.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cctype>
#include <cstdint>
#include <cstring>
#include <numbers>
#include <string_view>

#include <glm/gtc/quaternion.hpp>

#include "pack/GunPackParser.h"
#include "model/FunctionalBones.h"

namespace tacz::animation {
namespace {
using json = nlohmann::json;

void log(LogFn const& warn, std::string const& message) {
    if (warn) warn(message);
}

glm::vec3 vector(json const& value, LogFn const& warn) {
    if (!value.is_array() || value.size() < 3) throw pack::ParseError("animation: expected three-axis array");
    glm::vec3 result{0};
    for (int i = 0; i < 3; ++i) {
        if (value[i].is_string()) log(warn, "Molang is not supported: " + value[i].get<std::string>());
        else if (value[i].is_number()) result[i] = value[i].get<float>();
        else throw pack::ParseError("animation: invalid vector component");
        if (!std::isfinite(result[i])) throw pack::ParseError("animation: non-finite component");
    }
    return result;
}

std::optional<Keyframe> keyframe(json const& value, ChannelType type, LogFn const& warn) {
    Keyframe key;
    if (value.is_array()) key.pre = key.post = vector(value, warn);
    else if (value.is_object()) {
        bool pre = value.contains("pre") && value["pre"].is_array();
        bool post = value.contains("post") && value["post"].is_array();
        if (!pre && !post) {
            log(warn, "Animation keyframe without pre/post array ignored (Molang is not supported)");
            return std::nullopt;
        }
        key.pre = pre ? vector(value["pre"], warn) : vector(value["post"], warn);
        key.post = post ? vector(value["post"], warn) : key.pre;
        auto mode = value.value("lerp_mode", std::string{});
        // Rotation in Animations.java recognises only the exact lowercase catmullrom name.
        if (type != ChannelType::Rotation) {
            std::transform(mode.begin(), mode.end(), mode.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        }
        if (mode == "catmullrom") key.mode = LerpMode::CatmullRom;
        else if (type != ChannelType::Rotation && (mode == "spherical_linear" || mode == "spherical_squad")) {
            log(warn, "Spherical interpolation on a non-rotation Bedrock channel is not supported; using linear");
        }
    } else {
        log(warn, "Non-array animation keyframe ignored (Molang is not supported)");
        return std::nullopt;
    }
    float factor = type == ChannelType::Translation ? 1.f / 16.f
                 : type == ChannelType::Rotation ? std::numbers::pi_v<float> / 180.f : 1.f;
    key.pre *= factor;
    key.post *= factor;
    return key;
}

Channel parseChannel(std::string const& bone, ChannelType type, json const& value, LogFn const& warn) {
    Channel channel{bone, type, {}};
    if (value.is_string()) {
        log(warn, "Molang is not supported: " + value.get<std::string>());
    } else if (value.is_number() || value.is_array()) {
        // A scalar at channel level is replicated on all three axes by TACZ's serializer.
        auto v = value.is_number() ? json::array({value, value, value}) : value;
        if (auto k = keyframe(v, type, warn)) channel.keys.push_back(*k);
    } else if (value.is_object()) {
        std::map<double, Keyframe> sorted;
        for (auto const& [time, v] : value.items()) {
            double seconds;
            try {
                size_t end = 0;
                seconds = std::stod(time, &end);
                if (end != time.size() || !std::isfinite(seconds) || !std::isfinite(static_cast<float>(seconds))) {
                    throw std::invalid_argument("time");
                }
            } catch (...) {
                log(warn, "Molang is not supported: " + time);
                break;
            }
            if (auto k = keyframe(v, type, warn)) {
                k->time = static_cast<float>(seconds);
                sorted[seconds] = *k;
            }
        }
        for (auto const& [time, k] : sorted) channel.keys.push_back(k);
    }
    return channel;
}
} // namespace

glm::vec3 Channel::evaluate(float seconds) const {
    if (keys.empty()) return type == ChannelType::Scale ? glm::vec3{1} : glm::vec3{0};
    auto upper = std::upper_bound(keys.begin(), keys.end(), seconds, [](float t, Keyframe const& k) { return t < k.time; });
    size_t from = upper == keys.begin() ? 0 : static_cast<size_t>(upper - keys.begin() - 1);
    size_t to = std::min(from + 1, keys.size() - 1);
    float alpha = seconds <= keys.front().time ? 0.f : seconds >= keys.back().time ? 1.f
                : (seconds - keys[from].time) / (keys[to].time - keys[from].time);
    auto const& a = keys[from];
    auto const& b = keys[to];
    if (a.mode == LerpMode::CatmullRom || b.mode == LerpMode::CatmullRom) {
        if (keys.size() == 1) return alpha > 0 ? a.post : a.pre;
        // CustomInterpolator deliberately takes from.pre (not from.post) here, and the
        // preceding key's post. Endpoint neighbours are duplicated, even when from == to.
        auto p = keys[from == 0 ? 0 : from - 1].post;
        auto n = keys[to == keys.size() - 1 ? to : to + 1].pre;
        float t2 = alpha * alpha, t3 = alpha * t2;
        return (2.f * t3 - 3.f * t2 + 1.f) * a.pre + (-2.f * t3 + 3.f * t2) * b.pre
             + (t3 - 2.f * t2 + alpha) * ((b.pre - p) * 0.5f)
             + (t3 - t2) * ((n - a.pre) * 0.5f);
    }
    if (from == to) return alpha > 0 ? b.post : b.pre;
    if (a.mode == LerpMode::Step) return a.post;
    if (a.mode == LerpMode::Slerp) {
        glm::vec4 const qa = a.qPost;
        glm::vec4       qb = b.qPre;
        float           d  = qa.x * qb.x + qa.y * qb.y + qa.z * qb.z + qa.w * qb.w;
        if (d < 0.f) {
            d  = -d;
            qb = -qb;
        }
        glm::vec4 q;
        if (d > 0.9995f) {
            q = qa + (qb - qa) * alpha;
        } else {
            float const theta = std::acos(std::clamp(d, -1.f, 1.f));
            float const sinT  = std::sin(theta);
            float const w0    = std::sin((1.f - alpha) * theta) / sinT;
            float const w1    = std::sin(alpha * theta) / sinT;
            q                 = qa * w0 + qb * w1;
        }
        float const len = std::sqrt(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w);
        if (len > 1e-12f) q /= len;
        else q = {0.f, 0.f, 0.f, 1.f};
        double const sinrCosp = 2.0 * (q.w * q.x + q.y * q.z);
        double const cosrCosp = 1.0 - 2.0 * (q.x * q.x + q.y * q.y);
        float const  pitch    = static_cast<float>(std::atan2(sinrCosp, cosrCosp));
        double const sinp     = 2.0 * (q.w * q.y - q.z * q.x);
        float const  yaw      = std::abs(sinp) >= 1.0
            ? static_cast<float>(std::copysign(std::numbers::pi * 0.5, sinp))
            : static_cast<float>(std::asin(sinp));
        double const sinyCosp = 2.0 * (q.w * q.z + q.y * q.x);
        double const cosyCosp = 1.0 - 2.0 * (q.y * q.y + q.z * q.z);
        float const  roll     = static_cast<float>(std::atan2(sinyCosp, cosyCosp));
        return {pitch, yaw, roll};
    }
    return a.post * (1.f - alpha) + b.pre * alpha;
}

AnimationFile parseAnimationFile(json const& json, LogFn const& warn) {
    if (!json.is_object() || !json.contains("animations") || !json["animations"].is_object()) {
        throw pack::ParseError("animation: missing animations object");
    }
    AnimationFile file;
    auto sounds = pack::parseAnimationSounds(json);
    for (auto const& [name, value] : json["animations"].items()) {
        Animation animation;
        if (auto it = sounds.find(name); it != sounds.end()) animation.sounds = it->second;
        if (auto loop = value.find("loop"); loop != value.end()) {
            if (*loop == true) animation.playType = PlayType::Loop;
            else if (*loop == "hold_on_last_frame") animation.playType = PlayType::Hold;
        }
        if (auto bones = value.find("bones"); bones != value.end() && bones->is_object()) {
            for (auto const& [bone, channels] : bones->items()) {
                for (auto const& [key, type] : std::initializer_list<std::pair<char const*, ChannelType>>{
                         {"position", ChannelType::Translation}, {"rotation", ChannelType::Rotation}, {"scale", ChannelType::Scale}}) {
                    auto it = channels.find(key);
                    if (it == channels.end()) continue;
                    auto channel = parseChannel(bone, type, *it, warn);
                    if (channel.keys.empty()) continue; // TACZ cannot evaluate empty Molang channels safely
                    animation.duration = std::max(animation.duration, channel.keys.back().time);
                    animation.channels.push_back(std::move(channel));
                }
            }
        }
        // Animations.java ignores animation_length; ObjectAnimation uses the last channel /
        // sound key instead. Do not extend/trim a timeline to the Bedrock metadata length.
        // ObjectAnimation.setParticleChannel: particle_effects keys extend the timeline too.
        for (auto const* key : {"sound_effects", "particle_effects"}) {
            auto keys = value.find(key);
            if (keys == value.end() || !keys->is_object()) continue;
            for (auto const& [time, effect] : keys->items()) {
                try {
                    float t = std::stof(time);
                    if (std::isfinite(t)) animation.duration = std::max(animation.duration, t);
                } catch (...) {}
            }
        }
        file.emplace(name, std::move(animation));
    }
    return file;
}

namespace {

glm::vec4 javaToQuaternion(float pitch, float yaw, float roll) {
    double const cy = std::cos(roll * 0.5), sy = std::sin(roll * 0.5);
    double const cp = std::cos(yaw * 0.5), sp = std::sin(yaw * 0.5);
    double const cr = std::cos(pitch * 0.5), sr = std::sin(pitch * 0.5);
    return {
        static_cast<float>(cy * cp * sr - sy * sp * cr),
        static_cast<float>(sy * cp * sr + cy * sp * cr),
        static_cast<float>(sy * cp * cr - cy * sp * sr),
        static_cast<float>(cy * cp * cr + sy * sp * sr),
    };
}

glm::vec3 javaToEulerAngles(glm::vec4 const& q) {
    double const sinrCosp = 2.0 * (q.w * q.x + q.y * q.z);
    double const cosrCosp = 1.0 - 2.0 * (q.x * q.x + q.y * q.y);
    float const  pitch    = static_cast<float>(std::atan2(sinrCosp, cosrCosp));
    double const sinp     = 2.0 * (q.w * q.y - q.z * q.x);
    float const  yaw      = std::abs(sinp) >= 1.0
        ? static_cast<float>(std::copysign(std::numbers::pi * 0.5, sinp))
        : static_cast<float>(std::asin(sinp));
    double const sinyCosp = 2.0 * (q.w * q.z + q.y * q.x);
    double const cosyCosp = 1.0 - 2.0 * (q.y * q.y + q.z * q.z);
    float const  roll     = static_cast<float>(std::atan2(sinyCosp, cosyCosp));
    return {pitch, yaw, roll};
}

glm::vec4 javaInverseQuaternion(glm::vec4 const& q) {
    float const m2 = q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w;
    if (!(m2 > 1e-12f)) return {0.f, 0.f, 0.f, 1.f};
    return {-q.x / m2, -q.y / m2, -q.z / m2, q.w / m2};
}

glm::vec4 javaMulQuaternion(glm::vec4 const& q1, glm::vec4 const& q2) {
    return {
        q1.w * q2.x + q1.x * q2.w + q1.y * q2.z - q1.z * q2.y,
        q1.w * q2.y - q1.x * q2.z + q1.y * q2.w + q1.z * q2.x,
        q1.w * q2.z + q1.x * q2.y - q1.y * q2.x + q1.z * q2.w,
        q1.w * q2.w - q1.x * q2.x - q1.y * q2.y - q1.z * q2.z,
    };
}

std::string decodeBase64(std::string_view input) {
    static constexpr std::array<int8_t, 256> kDec = [] {
        std::array<int8_t, 256> t{};
        t.fill(-1);
        for (int i = 0; i < 26; ++i) {
            t[static_cast<size_t>('A' + i)] = static_cast<int8_t>(i);
            t[static_cast<size_t>('a' + i)] = static_cast<int8_t>(26 + i);
        }
        for (int i = 0; i < 10; ++i) t[static_cast<size_t>('0' + i)] = static_cast<int8_t>(52 + i);
        t[static_cast<size_t>('+')] = 62;
        t[static_cast<size_t>('/')] = 63;
        return t;
    }();
    std::string out;
    out.reserve((input.size() * 3) / 4);
    uint32_t acc  = 0;
    int      bits = 0;
    for (unsigned char c : input) {
        if (c == '=') break;
        int8_t const v = kDec[c];
        if (v < 0) continue;
        acc = (acc << 6) | static_cast<uint32_t>(v);
        bits += 6;
        if (bits >= 8) {
            bits -= 8;
            out.push_back(static_cast<char>((acc >> bits) & 0xFFu));
        }
    }
    return out;
}

int gltfTypeComponents(std::string_view type) {
    if (type == "SCALAR") return 1;
    if (type == "VEC2") return 2;
    if (type == "VEC3") return 3;
    if (type == "VEC4") return 4;
    return 0;
}

std::vector<float> readGltfFloatAccessor(
    json const&                    gltf,
    std::vector<std::string> const& buffers,
    size_t                         accessorIdx,
    int&                           outComponents
) {
    auto const& accessors = gltf.at("accessors");
    auto const& views     = gltf.at("bufferViews");
    if (accessorIdx >= accessors.size()) throw pack::ParseError("glTF: accessor index out of range");
    auto const& acc = accessors[accessorIdx];
    int const   compType = acc.value("componentType", 0);
    if (compType != 5126) throw pack::ParseError("glTF: only FLOAT (5126) animation accessors are supported");
    int const comps = gltfTypeComponents(acc.value("type", std::string{}));
    if (comps <= 0) throw pack::ParseError("glTF: unsupported accessor type");
    size_t const count = acc.value("count", size_t{0});
    outComponents      = comps;
    if (count == 0) return {};

    size_t const bvIdx = acc.at("bufferView").get<size_t>();
    if (bvIdx >= views.size()) throw pack::ParseError("glTF: bufferView index out of range");
    auto const&  bv         = views[bvIdx];
    size_t const bufIdx     = bv.value("buffer", size_t{0});
    if (bufIdx >= buffers.size()) throw pack::ParseError("glTF: buffer index out of range");
    auto const&  bytes      = buffers[bufIdx];
    size_t const bvOffset   = bv.value("byteOffset", size_t{0});
    size_t const accOffset  = acc.value("byteOffset", size_t{0});
    size_t const elemBytes  = static_cast<size_t>(comps) * sizeof(float);
    size_t const stride     = bv.value("byteStride", size_t{0}) ? bv.value("byteStride", size_t{0}) : elemBytes;
    size_t const baseOffset = bvOffset + accOffset;
    if (stride < elemBytes || baseOffset + (count - 1) * stride + elemBytes > bytes.size()) {
        throw pack::ParseError("glTF: accessor exceeds buffer bounds");
    }

    std::vector<float> values(count * static_cast<size_t>(comps));
    for (size_t i = 0; i < count; ++i) {
        std::memcpy(values.data() + i * static_cast<size_t>(comps), bytes.data() + baseOffset + i * stride, elemBytes);
    }
    return values;
}

} // namespace

AnimationFile parseGltfAnimationFile(
    json const&               gltfJson,
    GltfBoneInitialMap const& boneInitials,
    LogFn const&              warn,
    GltfBufferLoader const&   bufferLoader
) {
    if (!gltfJson.is_object()) throw pack::ParseError("glTF: root is not a JSON object");
    AnimationFile file;
    auto          animsIt = gltfJson.find("animations");
    if (animsIt == gltfJson.end() || !animsIt->is_array() || animsIt->empty()) return file;

    std::vector<std::string> buffers;
    if (auto bufsIt = gltfJson.find("buffers"); bufsIt != gltfJson.end() && bufsIt->is_array()) {
        buffers.reserve(bufsIt->size());
        for (auto const& buf : *bufsIt) {
            std::string const uri = buf.value("uri", std::string{});
            if (uri.starts_with("data:")) {
                auto const comma = uri.find(',');
                if (comma == std::string::npos) throw pack::ParseError("glTF: malformed data URI");
                buffers.push_back(decodeBase64(std::string_view(uri).substr(comma + 1)));
            } else if (!uri.empty() && bufferLoader) {
                auto loaded = bufferLoader(uri);
                if (!loaded) throw pack::ParseError("glTF: missing external buffer '" + uri + "'");
                buffers.push_back(std::move(*loaded));
            } else {
                buffers.emplace_back();
            }
        }
    }

    auto const& nodes = gltfJson.contains("nodes") && gltfJson["nodes"].is_array() ? gltfJson["nodes"] : json::array();

    for (auto const& animObj : *animsIt) {
        if (!animObj.is_object()) continue;
        std::string const animName = animObj.value("name", std::string{});
        if (animName.empty()) continue;

        auto const& channelsJson = animObj.contains("channels") && animObj["channels"].is_array()
            ? animObj["channels"] : json::array();
        auto const& samplersJson = animObj.contains("samplers") && animObj["samplers"].is_array()
            ? animObj["samplers"] : json::array();

        Animation animation;
        for (auto const& chObj : channelsJson) {
            if (!chObj.is_object() || !chObj.contains("target") || !chObj["target"].is_object()) continue;
            auto const& target = chObj["target"];
            if (!target.contains("node") || !target["node"].is_number_integer()) continue;
            size_t const nodeIdx = target["node"].get<size_t>();
            if (nodeIdx >= nodes.size() || !nodes[nodeIdx].is_object()) continue;
            std::string const nodeName = nodes[nodeIdx].value("name", std::string{});
            if (nodeName.empty()) continue;

            // Match Java BedrockAnimatedModel::supplyListeners: skip non-model nodes (e.g. cube meshes).
            auto initIt = boneInitials.find(nodeName);
            if (initIt == boneInitials.end()) continue;

            std::string const pathStr = target.value("path", std::string{});
            ChannelType       chType;
            if (pathStr == "translation") chType = ChannelType::Translation;
            else if (pathStr == "rotation") chType = ChannelType::Rotation;
            else if (pathStr == "scale") chType = ChannelType::Scale;
            else continue;

            size_t const samplerIdx = chObj.value("sampler", size_t{std::numeric_limits<size_t>::max()});
            if (samplerIdx >= samplersJson.size()) continue;
            auto const& samplerObj = samplersJson[samplerIdx];

            std::string const interpStr = samplerObj.value("interpolation", std::string{"LINEAR"});
            bool const        isStep    = (interpStr == "STEP");
            bool const        isCubic   = (interpStr == "CUBICSPLINE");

            int                inComps  = 0;
            int                outComps = 0;
            std::vector<float> times;
            std::vector<float> outputs;
            try {
                times   = readGltfFloatAccessor(gltfJson, buffers, samplerObj.at("input").get<size_t>(), inComps);
                outputs = readGltfFloatAccessor(gltfJson, buffers, samplerObj.at("output").get<size_t>(), outComps);
            } catch (std::exception const& e) {
                log(warn, "glTF channel " + animName + "/" + nodeName + ": " + e.what());
                continue;
            }
            if (inComps != 1 || times.empty()) continue;
            int const expectedComps = (chType == ChannelType::Rotation) ? 4 : 3;
            if (outComps != expectedComps) continue;
            size_t const numKeys       = times.size();
            size_t const elemsPerKey   = outputs.size() / numKeys;
            size_t const valueStride   = isCubic ? static_cast<size_t>(expectedComps * 3) : static_cast<size_t>(expectedComps);
            size_t const valueOffset   = isCubic ? static_cast<size_t>(expectedComps) : 0u;
            if (elemsPerKey < valueStride) continue;

            glm::vec4 const invRot = javaInverseQuaternion(
                javaToQuaternion(initIt->second.initialRotation.x, initIt->second.initialRotation.y, initIt->second.initialRotation.z)
            );
            glm::vec3 const invTrans = -initIt->second.recoverTranslation;

            Channel channel{nodeName, chType, {}};
            channel.keys.reserve(numKeys);
            LerpMode const mode = isStep
                ? LerpMode::Step
                : (chType == ChannelType::Rotation ? LerpMode::Slerp : LerpMode::Linear);

            for (size_t i = 0; i < numKeys; ++i) {
                float const t = times[i];
                if (!std::isfinite(t)) continue;
                float const* src = outputs.data() + i * valueStride + valueOffset;
                Keyframe     k;
                k.time = t;
                k.mode = mode;
                if (chType == ChannelType::Rotation) {
                    glm::vec4 const rawQ{src[0], src[1], src[2], src[3]};
                    if (!std::isfinite(rawQ.x) || !std::isfinite(rawQ.y) || !std::isfinite(rawQ.z) || !std::isfinite(rawQ.w)) continue;
                    glm::vec3 const euler = javaToEulerAngles(rawQ);
                    glm::vec4 const convQ = javaToQuaternion(-euler.x, -euler.y, euler.z);
                    glm::vec4 const relQ  = javaMulQuaternion(invRot, convQ);
                    k.qPre                = relQ;
                    k.qPost               = relQ;
                    k.pre                 = javaToEulerAngles(relQ);
                    k.post                = k.pre;
                } else if (chType == ChannelType::Translation) {
                    if (!std::isfinite(src[0]) || !std::isfinite(src[1]) || !std::isfinite(src[2])) continue;
                    // Animations.java lines 94-96:
                    //   values[i][0] = -values[i][0] + inverseValue[0]
                    //   values[i][1] = -(-values[i][1] + inverseValue[1])
                    //   values[i][2] = values[i][2] + inverseValue[2]
                    glm::vec3 const v{
                        -src[0] + invTrans.x,
                        -(-src[1] + invTrans.y),
                        src[2] + invTrans.z,
                    };
                    k.pre = k.post = v;
                } else {
                    if (!std::isfinite(src[0]) || !std::isfinite(src[1]) || !std::isfinite(src[2])) continue;
                    glm::vec3 const v{src[0], src[1], src[2]};
                    k.pre = k.post = v;
                }
                channel.keys.push_back(k);
            }
            if (channel.keys.empty()) continue;
            std::stable_sort(channel.keys.begin(), channel.keys.end(), [](Keyframe const& a, Keyframe const& b) {
                return a.time < b.time;
            });
            animation.duration = std::max(animation.duration, channel.keys.back().time);
            animation.channels.push_back(std::move(channel));
        }

        file.emplace(animName, std::move(animation));
    }
    return file;
}

std::optional<float> playbackTime(Animation const& animation, double seconds, PlayType type) {
    if (seconds > animation.duration) {
        if (type == PlayType::Stop) return std::nullopt;
        if (type == PlayType::Hold) return static_cast<float>(static_cast<double>(animation.duration) + 1e-9);
        seconds = animation.duration == 0 ? 0 : std::fmod(seconds, animation.duration);
    }
    return static_cast<float>(seconds);
}

void evaluate(Animation const& animation, float seconds, Pose& pose, bool blend) {
    Pose values;
    for (auto const& channel : animation.channels) {
        auto value = channel.evaluate(seconds);
        auto& bone = values[channel.bone];
        auto& target = channel.type == ChannelType::Translation ? bone.translation
                     : channel.type == ChannelType::Rotation ? bone.rotation : bone.scale;
        target = value;
    }
    compose(values, pose, blend);
}

void compose(Pose const& source, Pose& pose, bool blend) {
    for (auto const& [name, input] : source) {
        auto& bone = pose[name];
        for (auto type : {ChannelType::Translation, ChannelType::Rotation, ChannelType::Scale}) {
            auto const& src = type == ChannelType::Translation ? input.translation : type == ChannelType::Rotation ? input.rotation : input.scale;
            if (!src) continue;
            auto value = *src;
            auto& target = type == ChannelType::Translation ? bone.translation : type == ChannelType::Rotation ? bone.rotation : bone.scale;
            if (name == "constraint" && type != ChannelType::Scale) {
                // 1.2 constraint listeners take abs before component-max blending.
                // Pose retains radians / model units; abs commutes with conversion.
                value = glm::abs(value);
                if (blend) value = glm::max(value, target.value_or(glm::vec3(0)));
            } else if (name == "camera" && type == ChannelType::Rotation && blend) {
                auto q = model::blendCameraRotation(model::cameraBoneRotation(target.value_or(glm::vec3(0))), model::cameraBoneRotation(value));
                value = model::quaternionAngles(q)*glm::vec3(1,1,-1);
            } else if (blend && target) {
                if (type == ChannelType::Scale) value *= *target;
                else if (type == ChannelType::Rotation) {
                    // ModelRotateListener reads the existing additionalQuaternion back as Euler
                    // angles first. Canonicalise, rather than adding unbounded source angles.
                    auto q = glm::quat(*target);
                    glm::vec3 angles{
                        std::atan2(2.f * (q.w*q.x + q.y*q.z), 1.f - 2.f * (q.x*q.x + q.y*q.y)),
                        std::asin(std::clamp(2.f * (q.w*q.y - q.x*q.z), -1.f, 1.f)),
                        std::atan2(2.f * (q.w*q.z + q.y*q.x), 1.f - 2.f * (q.y*q.y + q.z*q.z))
                    };
                    value += angles;
                } else value += *target;
            }
            target = value;
        }
    }
}

} // namespace tacz::animation
