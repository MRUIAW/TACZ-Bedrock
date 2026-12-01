#pragma once

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

#include <glm/glm.hpp>
#include <nlohmann/json.hpp>

#include "model/GeoModel.h"

namespace tacz::model::scope {

enum class ScopeVisionMode : int {
    Normal           = 0,
    NightVisionGreen = 1,
    NightVisionWhite = 2,
    ThermalWhiteHot  = 3,
    ThermalBlackHot  = 4,
    ThermalIronbow   = 5,
};

inline bool isThermalVisionMode(ScopeVisionMode mode) {
    return mode == ScopeVisionMode::ThermalWhiteHot || mode == ScopeVisionMode::ThermalBlackHot
        || mode == ScopeVisionMode::ThermalIronbow;
}

inline ScopeVisionMode parseVisionMode(std::string_view name) {
    if (name == "NIGHT_VISION_GREEN") return ScopeVisionMode::NightVisionGreen;
    if (name == "NIGHT_VISION_WHITE") return ScopeVisionMode::NightVisionWhite;
    if (name == "THERMAL_WHITE_HOT") return ScopeVisionMode::ThermalWhiteHot;
    if (name == "THERMAL_BLACK_HOT") return ScopeVisionMode::ThermalBlackHot;
    if (name == "THERMAL_IRONBOW") return ScopeVisionMode::ThermalIronbow;
    return ScopeVisionMode::Normal;
}

inline uint32_t parseHexRgb(std::string_view text, uint32_t invalidFallback = 0xFFFFFFu) {
    if (!text.empty() && text.front() == '#') text.remove_prefix(1);
    if (text.size() != 6) return invalidFallback;
    uint32_t value = 0;
    for (unsigned char ch : text) {
        value <<= 4;
        if (ch >= '0' && ch <= '9') value |= static_cast<uint32_t>(ch - '0');
        else if (ch >= 'a' && ch <= 'f') value |= static_cast<uint32_t>(ch - 'a' + 10);
        else if (ch >= 'A' && ch <= 'F') value |= static_cast<uint32_t>(ch - 'A' + 10);
        else return invalidFallback;
    }
    return value;
}

struct ScopeLensConfig {
    float           distortion       = 0.05f;
    float           aberration       = 0.007f;
    float           edgeWidth        = 0.35f;
    float           vignetteStrength = 1.0f;
    float           vignetteWidth    = 0.35f;
    uint32_t        tintRgb          = 0x70AEE8u;
    float           tintStrength     = 0.2f;
    ScopeVisionMode visionMode       = ScopeVisionMode::Normal;
    float           visionGain       = 3.0f;
    float           visionNoise      = 0.025f;

    bool hasOverlay() const {
        return (vignetteStrength > 1e-4f && vignetteWidth > 1e-4f) || tintStrength > 1e-4f
            || visionMode == ScopeVisionMode::NightVisionGreen
            || visionMode == ScopeVisionMode::NightVisionWhite;
    }

    bool operator==(ScopeLensConfig const&) const = default;
};

inline float clampLensFloat(nlohmann::json const& obj, char const* key, float fallback, float minVal, float maxVal) {
    auto it = obj.find(key);
    if (it == obj.end() || !it->is_number()) return fallback;
    double const raw = it->get<double>();
    if (!std::isfinite(raw)) return fallback;
    return std::clamp(static_cast<float>(raw), minVal, maxVal);
}

inline ScopeLensConfig parseScopeLensConfig(nlohmann::json const& displayRaw) {
    ScopeLensConfig cfg;
    if (!displayRaw.is_object()) return cfg;
    auto it = displayRaw.find("scope_lens");
    if (it == displayRaw.end() || !it->is_object()) return cfg;
    auto const& lens     = *it;
    cfg.distortion       = clampLensFloat(lens, "distortion", 0.05f, 0.0f, 0.2f);
    cfg.aberration       = clampLensFloat(lens, "aberration", 0.007f, 0.0f, 0.03f);
    cfg.edgeWidth        = clampLensFloat(lens, "edge_width", 0.35f, 0.0f, 2.0f);
    cfg.vignetteStrength = clampLensFloat(lens, "vignette_strength", 1.0f, 0.0f, 1.0f);
    cfg.vignetteWidth    = clampLensFloat(lens, "vignette_width", 0.35f, 0.0f, 2.0f);
    if (auto tintIt = lens.find("tint"); tintIt != lens.end() && tintIt->is_string()) {
        cfg.tintRgb = parseHexRgb(tintIt->get<std::string_view>(), 0xFFFFFFu);
    }
    cfg.tintStrength = clampLensFloat(lens, "tint_strength", 0.2f, 0.0f, 1.0f);
    if (auto vmIt = lens.find("vision_mode"); vmIt != lens.end() && vmIt->is_string()) {
        cfg.visionMode = parseVisionMode(vmIt->get<std::string_view>());
    }
    cfg.visionGain  = clampLensFloat(lens, "vision_gain", 3.0f, 1.0f, 12.0f);
    cfg.visionNoise = clampLensFloat(lens, "vision_noise", 0.025f, 0.0f, 0.2f);
    return cfg;
}

struct ScopeLensSlotData {
    std::vector<Vertex>  quad; // 4 CCW vertices in scope-attachment space
    std::vector<uint8_t> rgba; // texSize * texSize * 4 straight RGBA8
    int                  size = 0;

    bool valid() const {
        return quad.size() == 4 && size > 0
            && rgba.size() == static_cast<size_t>(size) * static_cast<size_t>(size) * 4;
    }
};

namespace detail {

inline void edt1d(float const* f, int n, float* out, std::vector<int>& v, std::vector<float>& z) {
    constexpr float kInf = 1e20f;
    v[0]                 = 0;
    z[0]                 = -kInf;
    z[1]                 = kInf;
    int k                = 0;
    for (int q = 1; q < n; ++q) {
        float s = 0.0f;
        while (true) {
            int const vk = v[k];
            s            = ((f[q] + static_cast<float>(q * q)) - (f[vk] + static_cast<float>(vk * vk)))
              / static_cast<float>(2 * q - 2 * vk);
            if (s > z[k]) break;
            if (--k < 0) {
                k = 0;
                break;
            }
        }
        ++k;
        v[k]     = q;
        z[k]     = s;
        z[k + 1] = kInf;
    }
    k = 0;
    for (int q = 0; q < n; ++q) {
        while (z[k + 1] < static_cast<float>(q)) ++k;
        float const d = static_cast<float>(q - v[k]);
        out[q]        = d * d + f[v[k]];
    }
}

inline uint8_t sampleAlphaCutout(std::span<uint8_t const> pngRgba, int w, int h, glm::vec2 uv) {
    if (w <= 0 || h <= 0 || pngRgba.size() < static_cast<size_t>(w) * static_cast<size_t>(h) * 4) {
        return 255;
    }
    float u = uv.x - std::floor(uv.x);
    float v = uv.y - std::floor(uv.y);
    int   x = std::clamp(static_cast<int>(std::floor(u * static_cast<float>(w))), 0, w - 1);
    int   y = std::clamp(static_cast<int>(std::floor(v * static_cast<float>(h))), 0, h - 1);
    return pngRgba[(static_cast<size_t>(y) * static_cast<size_t>(w) + static_cast<size_t>(x)) * 4 + 3];
}

} // namespace detail

inline ScopeLensSlotData buildScopeLensSlot(
    std::span<Vertex const>  ocularQuadsInScopeSpace,
    glm::vec3 const&         eyePosInScopeSpace,
    std::span<uint8_t const> pngRgba,
    int                      pngW,
    int                      pngH,
    ScopeLensConfig const&   cfg,
    int                      texSize               = 512,
    std::span<Vertex const>  ringQuadsInScopeSpace = {}
) {
    ScopeLensSlotData out;
    if (ocularQuadsInScopeSpace.size() < 4 || texSize < 8 || !cfg.hasOverlay()) return out;

    size_t    bestQuadStart = 0;
    float     bestArea      = -1.0f;
    glm::vec3 bestNormal{0.0f, 0.0f, 1.0f};
    glm::vec3 centroid{0.0f};
    size_t    vertCount = 0;
    for (size_t q = 0; q + 4 <= ocularQuadsInScopeSpace.size(); q += 4) {
        for (size_t k = 0; k < 4; ++k) {
            centroid += ocularQuadsInScopeSpace[q + k].pos;
            ++vertCount;
        }
        glm::vec3 const e0 = ocularQuadsInScopeSpace[q + 1].pos - ocularQuadsInScopeSpace[q].pos;
        glm::vec3 const e1 = ocularQuadsInScopeSpace[q + 2].pos - ocularQuadsInScopeSpace[q].pos;
        glm::vec3 const e2 = ocularQuadsInScopeSpace[q + 3].pos - ocularQuadsInScopeSpace[q].pos;
        glm::vec3 const c0 = glm::cross(e0, e1);
        glm::vec3 const c1 = glm::cross(e1, e2);
        float const     a  = 0.5f * (glm::length(c0) + glm::length(c1));
        if (a > bestArea) {
            glm::vec3 n = c0 + c1;
            float const nl = glm::length(n);
            if (nl > 1e-6f) {
                bestArea      = a;
                bestQuadStart = q;
                bestNormal    = n / nl;
            }
        }
    }
    if (bestArea <= 1e-8f || vertCount == 0) return out;
    centroid /= static_cast<float>(vertCount);

    glm::vec3 nAxis = bestNormal;
    glm::vec3 const toEye = eyePosInScopeSpace - centroid;
    if (glm::dot(toEye, toEye) > 1e-8f) {
        if (glm::dot(nAxis, toEye) < 0.0f) nAxis = -nAxis;
    } else if (nAxis.z < 0.0f) {
        nAxis = -nAxis;
    }

    glm::vec3 refEdge = ocularQuadsInScopeSpace[bestQuadStart + 1].pos - ocularQuadsInScopeSpace[bestQuadStart].pos;
    refEdge -= nAxis * glm::dot(refEdge, nAxis);
    if (glm::dot(refEdge, refEdge) < 1e-8f) {
        glm::vec3 const up = std::abs(nAxis.y) < 0.9f ? glm::vec3{0.0f, 1.0f, 0.0f} : glm::vec3{1.0f, 0.0f, 0.0f};
        refEdge            = glm::cross(up, nAxis);
    }
    glm::vec3 const uAxis = glm::normalize(refEdge);
    glm::vec3 const vAxis = glm::normalize(glm::cross(nAxis, uAxis));

    float uMin = std::numeric_limits<float>::infinity();
    float uMax = -std::numeric_limits<float>::infinity();
    float vMin = std::numeric_limits<float>::infinity();
    float vMax = -std::numeric_limits<float>::infinity();
    double frontNSum = 0.0, frontWeight = 0.0, allNSum = 0.0;
    size_t allNCount = 0;

    for (size_t q = 0; q + 4 <= ocularQuadsInScopeSpace.size(); q += 4) {
        glm::vec3 const c0 = glm::cross(
            ocularQuadsInScopeSpace[q + 1].pos - ocularQuadsInScopeSpace[q].pos,
            ocularQuadsInScopeSpace[q + 2].pos - ocularQuadsInScopeSpace[q].pos
        );
        glm::vec3 const c1 = glm::cross(
            ocularQuadsInScopeSpace[q + 2].pos - ocularQuadsInScopeSpace[q].pos,
            ocularQuadsInScopeSpace[q + 3].pos - ocularQuadsInScopeSpace[q].pos
        );
        glm::vec3 const qn  = c0 + c1;
        float const     qnl = glm::length(qn);
        bool const      frontFacing = qnl > 1e-6f && glm::dot(qn / qnl, nAxis) > 0.5f;
        for (size_t k = 0; k < 4; ++k) {
            glm::vec3 const& p = ocularQuadsInScopeSpace[q + k].pos;
            float const      u = glm::dot(p, uAxis);
            float const      v = glm::dot(p, vAxis);
            float const      n = glm::dot(p, nAxis);
            uMin               = std::min(uMin, u);
            uMax               = std::max(uMax, u);
            vMin               = std::min(vMin, v);
            vMax               = std::max(vMax, v);
            allNSum += n;
            ++allNCount;
            if (frontFacing) {
                frontNSum += static_cast<double>(n) * static_cast<double>(qnl);
                frontWeight += static_cast<double>(qnl);
            }
        }
    }

    float const uSpan = uMax - uMin;
    float const vSpan = vMax - vMin;
    if (!(uSpan > 1e-6f && vSpan > 1e-6f)) return out;
    float const nPlane = frontWeight > 0.0 ? static_cast<float>(frontNSum / frontWeight)
                                           : static_cast<float>(allNSum / static_cast<double>(allNCount));

    // Use an isotropic (1:1 aspect) grid so EDT texel distances match physical aspect ratio.
    float const maxSpan   = std::max(uSpan, vSpan);
    float const innerSpan = static_cast<float>(texSize - 4);
    float const pad       = maxSpan * (2.0f / innerSpan);
    float const halfGrid  = 0.5f * maxSpan + pad;
    float const uMid      = 0.5f * (uMin + uMax);
    float const vMid      = 0.5f * (vMin + vMax);
    float const u0        = uMid - halfGrid;
    float const u1        = uMid + halfGrid;
    float const v0        = vMid - halfGrid;
    float const v1        = vMid + halfGrid;
    float const gridU     = u1 - u0;
    float const gridV     = v1 - v0;

    std::vector<uint8_t> inside(static_cast<size_t>(texSize) * static_cast<size_t>(texSize), 0);
    auto rasterTri2d = [&](glm::vec2 const& pa,
                           glm::vec2 const& pb,
                           glm::vec2 const& pc,
                           glm::vec2 const& uva,
                           glm::vec2 const& uvb,
                           glm::vec2 const& uvc,
                           uint8_t          value) {
        float const triMinX = std::min({pa.x, pb.x, pc.x});
        float const triMaxX = std::max({pa.x, pb.x, pc.x});
        float const triMinY = std::min({pa.y, pb.y, pc.y});
        float const triMaxY = std::max({pa.y, pb.y, pc.y});
        if (triMaxX < 0.0f || triMinX >= static_cast<float>(texSize) || triMaxY < 0.0f
            || triMinY >= static_cast<float>(texSize)) {
            return;
        }
        float const denom = (pb.y - pc.y) * (pa.x - pc.x) + (pc.x - pb.x) * (pa.y - pc.y);
        if (std::abs(denom) < 1e-6f) return;

        int const minX = std::clamp(static_cast<int>(std::floor(triMinX)), 0, texSize - 1);
        int const maxX = std::clamp(static_cast<int>(std::ceil(triMaxX)), 0, texSize - 1);
        int const minY = std::clamp(static_cast<int>(std::floor(triMinY)), 0, texSize - 1);
        int const maxY = std::clamp(static_cast<int>(std::ceil(triMaxY)), 0, texSize - 1);
        for (int y = minY; y <= maxY; ++y) {
            float const py = static_cast<float>(y) + 0.5f;
            for (int x = minX; x <= maxX; ++x) {
                size_t const idx = static_cast<size_t>(y) * texSize + x;
                if (value != 0 ? inside[idx] != 0 : inside[idx] == 0) continue;
                float const px = static_cast<float>(x) + 0.5f;
                float const w0 = ((pb.y - pc.y) * (px - pc.x) + (pc.x - pb.x) * (py - pc.y)) / denom;
                float const w1 = ((pc.y - pa.y) * (px - pc.x) + (pa.x - pc.x) * (py - pc.y)) / denom;
                float const w2 = 1.0f - w0 - w1;
                if (w0 < -1e-4f || w1 < -1e-4f || w2 < -1e-4f) continue;
                glm::vec2 const uv = uva * w0 + uvb * w1 + uvc * w2;
                if (detail::sampleAlphaCutout(pngRgba, pngW, pngH, uv) >= 26) {
                    inside[idx] = value;
                }
            }
        }
    };

    auto toTex2d = [&](glm::vec3 const& p) -> glm::vec2 {
        return {
            (glm::dot(p, uAxis) - u0) / gridU * static_cast<float>(texSize),
            (glm::dot(p, vAxis) - v0) / gridV * static_cast<float>(texSize),
        };
    };

    for (size_t q = 0; q + 4 <= ocularQuadsInScopeSpace.size(); q += 4) {
        auto const& a = ocularQuadsInScopeSpace[q];
        auto const& b = ocularQuadsInScopeSpace[q + 1];
        auto const& c = ocularQuadsInScopeSpace[q + 2];
        auto const& d = ocularQuadsInScopeSpace[q + 3];
        glm::vec2 const pa = toTex2d(a.pos), pb = toTex2d(b.pos), pc = toTex2d(c.pos), pd = toTex2d(d.pos);
        rasterTri2d(pa, pb, pc, a.uv, b.uv, c.uv, 1);
        rasterTri2d(pa, pc, pd, a.uv, c.uv, d.uv, 1);
    }

    int ixMin = texSize, ixMax = -1, iyMin = texSize, iyMax = -1;
    for (int y = 0; y < texSize; ++y) {
        for (int x = 0; x < texSize; ++x) {
            if (inside[static_cast<size_t>(y) * texSize + x]) {
                ixMin = std::min(ixMin, x);
                ixMax = std::max(ixMax, x);
                iyMin = std::min(iyMin, y);
                iyMax = std::max(iyMax, y);
            }
        }
    }
    if (ixMax < ixMin || iyMax < iyMin) return out;
    float const shortHalfRadius =
        std::max(1.0f, 0.5f * static_cast<float>(std::min(ixMax - ixMin + 1, iyMax - iyMin + 1)));

    std::vector<uint8_t> const insideBeforeRing = inside;

    // Perspective-project Part::Ring triangles from the eye onto the ocular plane and punch them out
    // so vignette hugs the visible aperture rather than getting buried behind ocular_ring.
    float const nEye = glm::dot(eyePosInScopeSpace, nAxis);
    if (!ringQuadsInScopeSpace.empty() && nEye > nPlane + 1e-3f) {
        float const nClipMax = nEye - 1e-3f;
        float const nClipMin = nPlane - 1e-3f;

        struct ClipVert {
            glm::vec3 pos;
            glm::vec2 uv;
        };

        auto clipHalfSpace = [](std::span<ClipVert const> inVerts,
                                std::array<ClipVert, 5>&  outVerts,
                                auto&&                    signedDist) -> size_t {
            size_t outCount = 0;
            for (size_t idx = 0; idx < inVerts.size(); ++idx) {
                auto const& curr   = inVerts[idx];
                auto const& next   = inVerts[(idx + 1) % inVerts.size()];
                float const dCurr  = signedDist(curr.pos);
                float const dNext  = signedDist(next.pos);
                bool const  inCurr = dCurr <= 0.0f;
                bool const  inNext = dNext <= 0.0f;
                if (inCurr && outCount < outVerts.size()) outVerts[outCount++] = curr;
                if (inCurr != inNext && outCount < outVerts.size()) {
                    float const alpha    = dCurr / (dCurr - dNext);
                    outVerts[outCount++] = ClipVert{
                        curr.pos + (next.pos - curr.pos) * alpha,
                        curr.uv + (next.uv - curr.uv) * alpha,
                    };
                }
            }
            return outCount;
        };

        auto punchTriangle = [&](Vertex const& va, Vertex const& vb, Vertex const& vc) {
            std::array<ClipVert, 3> const tri{
                ClipVert{va.pos, va.uv},
                ClipVert{vb.pos, vb.uv},
                ClipVert{vc.pos, vc.uv},
            };
            std::array<ClipVert, 5> stage1{};
            size_t const n1 = clipHalfSpace(tri, stage1, [&](glm::vec3 const& p) {
                return glm::dot(p, nAxis) - nClipMax;
            });
            if (n1 < 3) return;

            std::array<ClipVert, 5> clipped{};
            size_t const clippedCount = clipHalfSpace(
                std::span<ClipVert const>(stage1.data(), n1),
                clipped,
                [&](glm::vec3 const& p) { return nClipMin - glm::dot(p, nAxis); }
            );
            if (clippedCount < 3) return;

            std::array<glm::vec2, 5> proj2d{};
            for (size_t idx = 0; idx < clippedCount; ++idx) {
                float const     nP   = glm::dot(clipped[idx].pos, nAxis);
                float const     t    = (nEye - nPlane) / std::max(1e-4f, nEye - nP);
                glm::vec3 const proj = eyePosInScopeSpace + (clipped[idx].pos - eyePosInScopeSpace) * t;
                proj2d[idx]          = toTex2d(proj);
            }
            for (size_t k = 1; k + 1 < clippedCount; ++k) {
                rasterTri2d(
                    proj2d[0], proj2d[k], proj2d[k + 1], clipped[0].uv, clipped[k].uv, clipped[k + 1].uv, 0
                );
            }
        };

        for (size_t q = 0; q + 4 <= ringQuadsInScopeSpace.size(); q += 4) {
            punchTriangle(ringQuadsInScopeSpace[q], ringQuadsInScopeSpace[q + 1], ringQuadsInScopeSpace[q + 2]);
            punchTriangle(ringQuadsInScopeSpace[q], ringQuadsInScopeSpace[q + 2], ringQuadsInScopeSpace[q + 3]);
        }

        size_t remaining = 0;
        for (uint8_t px : inside) remaining += (px != 0) ? 1u : 0u;
        if (remaining < 16) {
            inside = insideBeforeRing;
        }
    }

    size_t const       count = static_cast<size_t>(texSize) * static_cast<size_t>(texSize);
    std::vector<float> bufA(count, 0.0f);
    std::vector<float> bufB(count, 0.0f);
    float const        kEdtInf = static_cast<float>(texSize * texSize * 4);
    for (size_t i = 0; i < count; ++i) bufA[i] = inside[i] ? kEdtInf : 0.0f;

    std::vector<int>   vScratch(static_cast<size_t>(texSize));
    std::vector<float> zScratch(static_cast<size_t>(texSize) + 1);
    std::vector<float> colIn(static_cast<size_t>(texSize));
    std::vector<float> colOut(static_cast<size_t>(texSize));

    for (int y = 0; y < texSize; ++y) {
        detail::edt1d(
            bufA.data() + static_cast<size_t>(y) * texSize,
            texSize,
            bufB.data() + static_cast<size_t>(y) * texSize,
            vScratch,
            zScratch
        );
    }
    for (int x = 0; x < texSize; ++x) {
        for (int y = 0; y < texSize; ++y) colIn[y] = bufB[static_cast<size_t>(y) * texSize + x];
        detail::edt1d(colIn.data(), texSize, colOut.data(), vScratch, zScratch);
        for (int y = 0; y < texSize; ++y) bufA[static_cast<size_t>(y) * texSize + x] = colOut[y];
    }

    glm::vec3 tColor{
        static_cast<float>((cfg.tintRgb >> 16) & 0xFFu) / 255.0f,
        static_cast<float>((cfg.tintRgb >> 8) & 0xFFu) / 255.0f,
        static_cast<float>(cfg.tintRgb & 0xFFu) / 255.0f,
    };
    float tAlpha = std::clamp(cfg.tintStrength * 0.45f, 0.0f, 0.65f);
    if (cfg.visionMode == ScopeVisionMode::NightVisionGreen) {
        tColor = {0.18f, 1.0f, 0.28f};
        tAlpha = 0.22f;
    } else if (cfg.visionMode == ScopeVisionMode::NightVisionWhite) {
        tColor = {0.82f, 0.94f, 1.0f};
        tAlpha = 0.18f;
    }

    out.size = texSize;
    out.rgba.assign(count * 4, 0);
    for (size_t i = 0; i < count; ++i) {
        if (!insideBeforeRing[i]) continue;
        float const distTexels = inside[i] ? std::max(0.0f, std::sqrt(bufA[i]) - 0.5f) : 0.0f;
        float const normDist   = distTexels / shortHalfRadius;
        float       edge       = 0.0f;
        if (cfg.vignetteStrength > 0.0f && cfg.vignetteWidth > 0.0f) {
            float const falloff = normDist / (0.155f * cfg.vignetteWidth);
            edge                = std::clamp(std::exp(-falloff * falloff) * cfg.vignetteStrength, 0.0f, 1.0f);
        }
        float const outA = std::clamp(edge + tAlpha * (1.0f - edge), 0.0f, 1.0f);
        glm::vec3   outRgb{0.0f};
        if (outA > 1e-5f) {
            outRgb = tColor * (tAlpha * (1.0f - edge) / outA);
        }
        out.rgba[i * 4 + 0] = static_cast<uint8_t>(std::lround(std::clamp(outRgb.r, 0.0f, 1.0f) * 255.0f));
        out.rgba[i * 4 + 1] = static_cast<uint8_t>(std::lround(std::clamp(outRgb.g, 0.0f, 1.0f) * 255.0f));
        out.rgba[i * 4 + 2] = static_cast<uint8_t>(std::lround(std::clamp(outRgb.b, 0.0f, 1.0f) * 255.0f));
        out.rgba[i * 4 + 3] = static_cast<uint8_t>(std::lround(outA * 255.0f));
    }

    auto makePos = [&](float u, float v) -> glm::vec3 { return u * uAxis + v * vAxis + nPlane * nAxis; };
    out.quad     = {
        Vertex{makePos(u0, v0), {0.0f, 0.0f}, nAxis},
        Vertex{makePos(u1, v0), {1.0f, 0.0f}, nAxis},
        Vertex{makePos(u1, v1), {1.0f, 1.0f}, nAxis},
        Vertex{makePos(u0, v1), {0.0f, 1.0f}, nAxis},
    };
    return out;
}

} // namespace tacz::model::scope
