#pragma once

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "tacz/api/Macro.h"
#include "tacz/api/modifier/Modifier.h"

namespace tacz::api::modifier {

namespace detail {
TACZ_NDAPI double evalModifierScripts(
    double                          currentValue,
    double                          defaultValue,
    std::vector<std::string> const& scripts
);
} // namespace detail

// Mirrors com.tacz.guns.api.modifier.ParameterizedCache<T>.
template <typename T = double>
class ParameterizedCache {
public:
    ParameterizedCache() = default;

    ParameterizedCache(
        std::vector<Modifier> const& modifiers,
        double                       defaultAddend     = 0.0,
        double                       defaultPercent    = 0.0,
        double                       defaultMultiplier = 1.0
    )
    : mAddend(defaultAddend),
      mPercent(defaultPercent),
      mMultiplier(defaultMultiplier) {
        for (auto const& m : modifiers) {
            mAddend += m.addend;
            mPercent += m.percent;
            mMultiplier *= std::max(m.multiplier, 0.0);
            if (!m.function.empty()) {
                mScripts.push_back(m.function);
            }
        }
    }

    [[nodiscard]] static ParameterizedCache<T> of(T defaultValue) {
        ParameterizedCache<T> cache;
        cache.mDefaultValue = static_cast<double>(defaultValue);
        return cache;
    }

    [[nodiscard]] static ParameterizedCache<T> of(
        std::vector<Modifier> const& modifiers,
        T                            defaultValue
    ) {
        ParameterizedCache<T> cache(modifiers);
        cache.mDefaultValue = static_cast<double>(defaultValue);
        return cache;
    }

    [[nodiscard]] T evalArithmetic(
        double defaultValue,
        double extraAddend     = 0.0,
        double extraPercent    = 0.0,
        double extraMultiplier = 1.0
    ) const noexcept {
        double const addend     = defaultValue + mAddend + extraAddend;
        double const percent    = std::max(1.0 + mPercent + extraPercent, 0.0);
        double const multiplier = mMultiplier * std::max(extraMultiplier, 0.0);
        double const value      = addend * percent * multiplier;
        return static_cast<T>(std::isfinite(value) ? value : defaultValue);
    }

    [[nodiscard]] T evalArithmetic() const noexcept { return evalArithmetic(mDefaultValue); }

    [[nodiscard]] T eval(double defaultValue) const {
        return eval(defaultValue, 0.0, 0.0, 1.0);
    }

    [[nodiscard]] T eval(
        double defaultValue,
        double extraAddend,
        double extraPercent,
        double extraMultiplier
    ) const {
        double value = static_cast<double>(evalArithmetic(defaultValue, extraAddend, extraPercent, extraMultiplier));
        if (!mScripts.empty()) {
            value = detail::evalModifierScripts(value, defaultValue, mScripts);
        }
        if (!std::isfinite(value)) value = defaultValue;
        return static_cast<T>(value);
    }

    [[nodiscard]] T eval() const { return eval(mDefaultValue); }

    [[nodiscard]] double                          getDefaultValue() const noexcept { return mDefaultValue; }
    [[nodiscard]] double                          getAddend() const noexcept { return mAddend; }
    [[nodiscard]] double                          getPercent() const noexcept { return mPercent; }
    [[nodiscard]] double                          getMultiplier() const noexcept { return mMultiplier; }
    [[nodiscard]] std::vector<std::string> const& getScripts() const noexcept { return mScripts; }

private:
    double                   mDefaultValue = 0.0;
    double                   mAddend       = 0.0;
    double                   mPercent      = 0.0;
    double                   mMultiplier   = 1.0;
    std::vector<std::string> mScripts;
};

} // namespace tacz::api::modifier
