#pragma once

#include <utility>

namespace tacz::api::modifier {

// Mirrors com.tacz.guns.api.modifier.CacheValue<T>.
template <typename T>
class CacheValue {
public:
    CacheValue() = default;
    explicit CacheValue(T value) : mValue(std::move(value)) {}

    [[nodiscard]] T const& getValue() const noexcept { return mValue; }
    [[nodiscard]] T&       getValue() noexcept { return mValue; }

    void setValue(T value) { mValue = std::move(value); }

private:
    T mValue{};
};

} // namespace tacz::api::modifier
