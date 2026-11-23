#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "pack/ResourceId.h"

namespace tacz::model {
namespace detail {

inline std::size_t labPbrRgbaByteCount(std::size_t availableBytes, int width, int height) {
    if (width <= 0 || height <= 0) return 0;
    auto w = static_cast<std::size_t>(width);
    auto h = static_cast<std::size_t>(height);
    if (w > availableBytes / 4 / h) return 0;
    return w * h * 4;
}

} // namespace detail

inline std::vector<uint8_t> convertLabPbrSpecularToMers(std::span<uint8_t const> labS, int width, int height) {
    std::vector<uint8_t> mers(detail::labPbrRgbaByteCount(labS.size(), width, height));
    for (std::size_t i = 0; i < mers.size(); i += 4) {
        int porosityOrSubsurface = labS[i + 2];
        mers[i] = labS[i + 1] >= 230 ? 255 : 0;
        mers[i + 1] = labS[i + 3] < 255 ? labS[i + 3] : 0;
        mers[i + 2] = 255 - labS[i];
        mers[i + 3] = porosityOrSubsurface >= 65
            ? static_cast<uint8_t>(((porosityOrSubsurface - 65) * 255 + 95) / 190) : 0;
    }
    return mers;
}

inline std::vector<uint8_t> convertLabPbrNormalToBedrock(std::span<uint8_t const> labN, int width, int height) {
    std::vector<uint8_t> normal(detail::labPbrRgbaByteCount(labN.size(), width, height));
    for (std::size_t i = 0; i < normal.size(); i += 4) {
        normal[i + 3] = 255;
        if (labN[i] == 0 && labN[i + 1] == 0) {
            normal[i] = 128;
            normal[i + 1] = 128;
            normal[i + 2] = 255;
            continue;
        }
        float nx = (labN[i] / 255.f) * 2.f - 1.f;
        float ny = (labN[i + 1] / 255.f) * 2.f - 1.f;
        float nz = std::sqrt(std::max(0.f, 1.f - nx * nx - ny * ny));
        normal[i] = labN[i];
        normal[i + 1] = labN[i + 1];
        normal[i + 2] = static_cast<uint8_t>(std::clamp(std::lround((nz * 0.5f + 0.5f) * 255.f), 0l, 255l));
    }
    return normal;
}

inline std::string pbrCompanionAssetPath(pack::ResourceId const& textureId, std::string_view suffix) {
    std::string_view path = textureId.path;
    if (path.ends_with(".png")) path.remove_suffix(4);
    auto asset = "assets/" + textureId.ns + "/textures/";
    asset.append(path).append(suffix).append(".png");
    return asset;
}

} // namespace tacz::model
