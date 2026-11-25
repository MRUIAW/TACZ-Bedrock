#pragma once

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <deque>
#include <optional>
#include <string>
#include <string_view>

#include <glm/glm.hpp>
#include <nlohmann/json.hpp>

namespace tacz::model::hitboxdebug {

inline constexpr float HitMarkerSize = 0.08f;
inline constexpr float HitMarkerHalfExtent = HitMarkerSize * 0.5f;
inline constexpr float HitMarkerWireHalfExtent = HitMarkerHalfExtent + 0.001f;
inline constexpr int64_t HitMarkerLifetimeMs = 3000;
inline constexpr int64_t HitMarkerFadeMs = 500;
inline constexpr size_t HitMarkerCapacity = 256;

inline constexpr glm::vec4 HeadshotWireColor{1.0f, 0.85f, 0.10f, 1.0f};
inline constexpr glm::vec4 HitCubeFillColor{1.0f, 0.15f, 0.90f, 0.45f};
inline constexpr glm::vec4 HitCubeWireColor{1.0f, 0.35f, 1.00f, 1.0f};

struct LamiumOverlayState {
    bool   hitboxes       = false;
    double hitboxDistance = 64.0;
};

inline std::optional<LamiumOverlayState> parseLamiumSettingsJson(std::string_view text) {
    auto json = nlohmann::json::parse(text, nullptr, false);
    if (json.is_discarded() || !json.is_object()) return std::nullopt;
    auto overlaysIt = json.find("overlays");
    if (overlaysIt == json.end() || !overlaysIt->is_object()) return std::nullopt;

    LamiumOverlayState out;
    auto const& overlays = *overlaysIt;
    if (auto it = overlays.find("hitboxes"); it != overlays.end()) {
        if (!it->is_boolean()) return std::nullopt;
        out.hitboxes = it->get<bool>();
    }
    if (auto it = overlays.find("hitboxDistance"); it != overlays.end()) {
        if (it->is_number()) {
            double const dist = it->get<double>();
            if (std::isfinite(dist) && dist > 0.0) {
                out.hitboxDistance = std::clamp(dist, 1.0, 512.0);
            }
        }
    }
    return out;
}

struct Box {
    glm::vec3 min{};
    glm::vec3 max{};

    [[nodiscard]] bool valid() const {
        return max.x > min.x && max.y > min.y && max.z > min.z;
    }
};

inline std::optional<Box> computeHeadshotBox(
    glm::dvec3 aabbMin,
    glm::dvec3 aabbMax,
    double     eyeY,
    bool       isPlayer   = false,
    bool       isCrawling = false,
    bool       isSneaking = false
) {
    if (!std::isfinite(eyeY) || !std::isfinite(aabbMin.x) || !std::isfinite(aabbMin.y)
        || !std::isfinite(aabbMin.z) || !std::isfinite(aabbMax.x) || !std::isfinite(aabbMax.y)
        || !std::isfinite(aabbMax.z)) {
        return std::nullopt;
    }
    if (isPlayer && !isCrawling && !isSneaking) {
        aabbMax.y += 0.0625;
    }
    double const yMin = std::max(aabbMin.y, eyeY - 0.25);
    double const yMax = std::min(aabbMax.y, eyeY + 0.25);
    if (!(yMax > yMin) || !(aabbMax.x > aabbMin.x) || !(aabbMax.z > aabbMin.z)) {
        return std::nullopt;
    }
    return Box{
        glm::vec3{static_cast<float>(aabbMin.x), static_cast<float>(yMin), static_cast<float>(aabbMin.z)},
        glm::vec3{static_cast<float>(aabbMax.x), static_cast<float>(yMax), static_cast<float>(aabbMax.z)}
    };
}

struct HitMessage {
    int32_t    dimension = 0;
    glm::dvec3 pos{};
    bool       entityHit = false;
    bool       headshot  = false;
};

inline constexpr size_t EncodedHitSize = 1 + 4 + 1 + 24;

inline std::string encodeHit(HitMessage const& m) {
    if (!std::isfinite(m.pos.x) || !std::isfinite(m.pos.y) || !std::isfinite(m.pos.z)) {
        return {};
    }
    std::string out;
    out.reserve(EncodedHitSize);
    auto put = [&]<class T>(T v) {
        for (auto b : std::bit_cast<std::array<uint8_t, sizeof(T)>>(v)) {
            out += static_cast<char>(b);
        }
    };
    put(uint8_t{1});
    put(m.dimension);
    uint8_t const flags = static_cast<uint8_t>((m.entityHit ? 1 : 0) | (m.headshot ? 2 : 0));
    put(flags);
    for (int i = 0; i < 3; ++i) put(m.pos[i]);
    return out;
}

inline std::optional<HitMessage> decodeHit(std::string_view bytes) {
    if (bytes.size() != EncodedHitSize) return std::nullopt;
    size_t at = 0;
    auto get  = [&]<class T>() {
        std::array<uint8_t, sizeof(T)> v{};
        for (auto& b : v) b = static_cast<uint8_t>(bytes[at++]);
        return std::bit_cast<T>(v);
    };
    if (get.operator()<uint8_t>() != 1) return std::nullopt;
    HitMessage m;
    m.dimension         = get.operator()<int32_t>();
    uint8_t const flags = get.operator()<uint8_t>();
    if ((flags & ~uint8_t{3}) != 0) return std::nullopt;
    m.entityHit = (flags & 1) != 0;
    m.headshot  = (flags & 2) != 0;
    for (int i = 0; i < 3; ++i) {
        m.pos[i] = get.operator()<double>();
        if (!std::isfinite(m.pos[i]) || std::abs(m.pos[i]) > 3.0e7) return std::nullopt;
    }
    return m;
}

inline float alphaFactor(
    int64_t ageMs,
    int64_t lifetimeMs = HitMarkerLifetimeMs,
    int64_t fadeMs     = HitMarkerFadeMs
) {
    if (lifetimeMs <= 0 || ageMs >= lifetimeMs) return 0.0f;
    if (ageMs < 0) return 1.0f;
    int64_t const fadeStart = std::max<int64_t>(0, lifetimeMs - std::max<int64_t>(0, fadeMs));
    if (ageMs <= fadeStart || fadeMs <= 0) return 1.0f;
    return std::clamp(static_cast<float>(lifetimeMs - ageMs) / static_cast<float>(fadeMs), 0.0f, 1.0f);
}

struct HitMarker {
    int32_t    dimension = 0;
    glm::dvec3 pos{};
    bool       entityHit = false;
    bool       headshot  = false;
    int64_t    createdMs = 0;
};

struct HitMarkerPool {
    std::deque<HitMarker> markers;
    size_t                capacity = HitMarkerCapacity;

    void prune(int64_t nowMs, int64_t lifetimeMs = HitMarkerLifetimeMs) {
        std::erase_if(markers, [&](HitMarker const& m) {
            return (nowMs - m.createdMs) >= lifetimeMs;
        });
    }

    void add(HitMarker const& m, int64_t nowMs, int64_t lifetimeMs = HitMarkerLifetimeMs) {
        prune(nowMs, lifetimeMs);
        while (capacity > 0 && markers.size() >= capacity) {
            markers.pop_front();
        }
        if (capacity > 0) {
            markers.push_back(m);
        }
    }

    void clear() { markers.clear(); }
};

inline std::array<glm::vec3, 24> boxWireframeVertices(glm::vec3 const& min, glm::vec3 const& max) {
    glm::vec3 const c000{min.x, min.y, min.z};
    glm::vec3 const c100{max.x, min.y, min.z};
    glm::vec3 const c110{max.x, max.y, min.z};
    glm::vec3 const c010{min.x, max.y, min.z};
    glm::vec3 const c001{min.x, min.y, max.z};
    glm::vec3 const c101{max.x, min.y, max.z};
    glm::vec3 const c111{max.x, max.y, max.z};
    glm::vec3 const c011{min.x, max.y, max.z};
    return {
        c000, c100, c100, c101, c101, c001, c001, c000, // bottom
        c010, c110, c110, c111, c111, c011, c011, c010, // top
        c000, c010, c100, c110, c101, c111, c001, c011  // verticals
    };
}

inline std::array<glm::vec3, 24> boxSolidQuadVertices(glm::vec3 const& min, glm::vec3 const& max) {
    glm::vec3 const c000{min.x, min.y, min.z};
    glm::vec3 const c100{max.x, min.y, min.z};
    glm::vec3 const c110{max.x, max.y, min.z};
    glm::vec3 const c010{min.x, max.y, min.z};
    glm::vec3 const c001{min.x, min.y, max.z};
    glm::vec3 const c101{max.x, min.y, max.z};
    glm::vec3 const c111{max.x, max.y, max.z};
    glm::vec3 const c011{min.x, max.y, max.z};
    // Single-sided outward-wound faces for DisableCulling + Blending without double-blending.
    return {
        c000, c010, c110, c100, // -Z
        c001, c101, c111, c011, // +Z
        c000, c001, c011, c010, // -X
        c100, c110, c111, c101, // +X
        c000, c100, c101, c001, // -Y
        c010, c011, c111, c110  // +Y
    };
}

} // namespace tacz::model::hitboxdebug
