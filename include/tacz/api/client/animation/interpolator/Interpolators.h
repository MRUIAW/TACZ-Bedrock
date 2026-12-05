#pragma once

#include <algorithm>
#include <cmath>
#include <vector>

#include "tacz/api/client/animation/interpolator/Interpolator.h"

namespace tacz::api::client::animation::interpolator {

// Mirrors com.tacz.guns.api.client.animation.interpolator.Linear.
class Linear final : public Interpolator {
public:
    void compile(std::vector<std::vector<float>> const& valueArray) override { mValues = valueArray; }

    void interpolate(size_t indexFrom, size_t indexTo, float alpha, std::vector<float>& result) const override {
        if (indexFrom >= mValues.size() || indexTo >= mValues.size()) return;
        auto const& from = mValues[indexFrom];
        auto const& to   = mValues[indexTo];
        size_t const dim = from.size() == 6 || from.size() == 8 ? from.size() / 2 : from.size();
        size_t const fromOff = (from.size() == dim * 2) ? dim : 0;
        result.resize(dim);
        for (size_t i = 0; i < dim; ++i) {
            float const a = from[fromOff + i];
            float const b = i < to.size() ? to[i] : a;
            result[i]     = a + (b - a) * alpha;
        }
    }

private:
    std::vector<std::vector<float>> mValues;
};

// Mirrors com.tacz.guns.api.client.animation.interpolator.Step.
class Step final : public Interpolator {
public:
    void compile(std::vector<std::vector<float>> const& valueArray) override { mValues = valueArray; }

    void interpolate(size_t indexFrom, size_t indexTo, float alpha, std::vector<float>& result) const override {
        if (indexFrom >= mValues.size() || indexTo >= mValues.size()) return;
        auto const& src = (alpha >= 1.0f) ? mValues[indexTo] : mValues[indexFrom];
        size_t const dim = src.size() == 6 || src.size() == 8 ? src.size() / 2 : src.size();
        size_t const off = (alpha < 1.0f && src.size() == dim * 2) ? dim : 0;
        result.resize(dim);
        for (size_t i = 0; i < dim; ++i) {
            result[i] = src[off + i];
        }
    }

private:
    std::vector<std::vector<float>> mValues;
};

// Mirrors com.tacz.guns.api.client.animation.interpolator.SLerp (4-component quaternion [x, y, z, w]).
class SLerp final : public Interpolator {
public:
    void compile(std::vector<std::vector<float>> const& valueArray) override { mValues = valueArray; }

    void interpolate(size_t indexFrom, size_t indexTo, float alpha, std::vector<float>& result) const override {
        if (indexFrom >= mValues.size() || indexTo >= mValues.size()) return;
        auto const& from = mValues[indexFrom];
        auto const& to   = mValues[indexTo];
        if (from.size() < 4 || to.size() < 4) return;

        size_t const fromOff = (from.size() >= 8) ? 4 : 0;
        float        ax      = from[fromOff + 0];
        float        ay      = from[fromOff + 1];
        float        az      = from[fromOff + 2];
        float        aw      = from[fromOff + 3];
        float        bx      = to[0];
        float        by      = to[1];
        float        bz      = to[2];
        float        bw      = to[3];

        float dot = ax * bx + ay * by + az * bz + aw * bw;
        if (dot < 0.0f) {
            dot = -dot;
            bx  = -bx;
            by  = -by;
            bz  = -bz;
            bw  = -bw;
        }

        result.resize(4);
        if (dot > 0.9995f) {
            result[0] = ax + alpha * (bx - ax);
            result[1] = ay + alpha * (by - ay);
            result[2] = az + alpha * (bz - az);
            result[3] = aw + alpha * (bw - aw);
        } else {
            float const theta0    = std::acos(std::clamp(dot, -1.0f, 1.0f));
            float const theta     = theta0 * alpha;
            float const sinTheta0 = std::sin(theta0);
            float const s0        = std::cos(theta) - dot * std::sin(theta) / sinTheta0;
            float const s1        = std::sin(theta) / sinTheta0;
            result[0]             = s0 * ax + s1 * bx;
            result[1]             = s0 * ay + s1 * by;
            result[2]             = s0 * az + s1 * bz;
            result[3]             = s0 * aw + s1 * bw;
        }

        float const len = std::sqrt(
            result[0] * result[0] + result[1] * result[1] + result[2] * result[2] + result[3] * result[3]
        );
        if (len > 1e-6f) {
            for (float& v : result) v /= len;
        }
    }

private:
    std::vector<std::vector<float>> mValues;
};

// Mirrors com.tacz.guns.api.client.animation.interpolator.Spline (Catmull-Rom).
class Spline final : public Interpolator {
public:
    void compile(std::vector<std::vector<float>> const& valueArray) override { mValues = valueArray; }

    void interpolate(size_t indexFrom, size_t indexTo, float alpha, std::vector<float>& result) const override {
        if (mValues.empty() || indexFrom >= mValues.size() || indexTo >= mValues.size()) return;
        size_t const i0 = indexFrom > 0 ? indexFrom - 1 : indexFrom;
        size_t const i3 = (indexTo + 1 < mValues.size()) ? indexTo + 1 : indexTo;

        auto samplePost = [&](size_t idx, size_t dim) -> float const* {
            auto const& v = mValues[idx];
            return v.data() + (v.size() == dim * 2 ? dim : 0);
        };
        auto samplePre = [&](size_t idx) -> float const* { return mValues[idx].data(); };

        auto const&  from = mValues[indexFrom];
        size_t const dim  = from.size() == 6 || from.size() == 8 ? from.size() / 2 : from.size();
        result.resize(dim);

        float const* p0 = samplePost(i0, dim);
        float const* p1 = samplePost(indexFrom, dim);
        float const* p2 = samplePre(indexTo);
        float const* p3 = samplePre(i3);

        float const t  = alpha;
        float const t2 = t * t;
        float const t3 = t2 * t;
        for (size_t i = 0; i < dim; ++i) {
            result[i] = 0.5f
                      * ((2.0f * p1[i]) + (-p0[i] + p2[i]) * t
                         + (2.0f * p0[i] - 5.0f * p1[i] + 4.0f * p2[i] - p3[i]) * t2
                         + (-p0[i] + 3.0f * p1[i] - 3.0f * p2[i] + p3[i]) * t3);
        }
    }

private:
    std::vector<std::vector<float>> mValues;
};

} // namespace tacz::api::client::animation::interpolator
