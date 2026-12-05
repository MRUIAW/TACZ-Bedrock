#pragma once

#include <utility>
#include <vector>

#include "tacz/api/modifier/Modifier.h"
#include "tacz/api/modifier/ParameterizedCache.h"

namespace tacz::api::modifier {

// Mirrors com.tacz.guns.api.modifier.ParameterizedCachePair<L, R>.
template <typename L = double, typename R = double>
class ParameterizedCachePair {
public:
    ParameterizedCachePair() = default;

    ParameterizedCachePair(ParameterizedCache<L> left, ParameterizedCache<R> right)
    : mLeft(std::move(left)),
      mRight(std::move(right)) {}

    [[nodiscard]] static ParameterizedCachePair<L, R> of(L defaultLeft, R defaultRight) {
        return ParameterizedCachePair<L, R>(
            ParameterizedCache<L>::of(defaultLeft),
            ParameterizedCache<R>::of(defaultRight)
        );
    }

    [[nodiscard]] static ParameterizedCachePair<L, R> of(
        std::vector<Modifier> const& leftModifiers,
        std::vector<Modifier> const& rightModifiers,
        L                            defaultLeft,
        R                            defaultRight
    ) {
        return ParameterizedCachePair<L, R>(
            ParameterizedCache<L>::of(leftModifiers, defaultLeft),
            ParameterizedCache<R>::of(rightModifiers, defaultRight)
        );
    }

    [[nodiscard]] ParameterizedCache<L> const& left() const noexcept { return mLeft; }
    [[nodiscard]] ParameterizedCache<R> const& right() const noexcept { return mRight; }
    [[nodiscard]] ParameterizedCache<L>&       left() noexcept { return mLeft; }
    [[nodiscard]] ParameterizedCache<R>&       right() noexcept { return mRight; }

    [[nodiscard]] std::pair<L, R> evalArithmetic(double defaultLeft, double defaultRight) const noexcept {
        return {mLeft.evalArithmetic(defaultLeft), mRight.evalArithmetic(defaultRight)};
    }

    [[nodiscard]] std::pair<L, R> evalArithmetic() const noexcept {
        return {mLeft.evalArithmetic(), mRight.evalArithmetic()};
    }

    [[nodiscard]] std::pair<L, R> eval(double defaultLeft, double defaultRight) const {
        return {mLeft.eval(defaultLeft), mRight.eval(defaultRight)};
    }

    [[nodiscard]] std::pair<L, R> eval() const { return {mLeft.eval(), mRight.eval()}; }

private:
    ParameterizedCache<L> mLeft;
    ParameterizedCache<R> mRight;
};

} // namespace tacz::api::modifier
