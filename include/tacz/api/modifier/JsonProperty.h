#pragma once

#include <string>
#include <utility>
#include <vector>

namespace tacz::api::modifier {

struct ModifierComponent {
    std::string key;
    std::string formattedText;
    bool        isPositive = true;
};

// Mirrors com.tacz.guns.api.modifier.JsonProperty<T>.
template <typename T>
class JsonProperty {
public:
    JsonProperty() = default;
    explicit JsonProperty(T value) : mValue(std::move(value)) {}
    virtual ~JsonProperty() = default;

    virtual void initComponents() {}

    [[nodiscard]] T const& getValue() const noexcept { return mValue; }
    [[nodiscard]] T&       getValue() noexcept { return mValue; }
    void                   setValue(T value) { mValue = std::move(value); }

    [[nodiscard]] std::vector<ModifierComponent> const& getComponents() const noexcept { return mComponents; }

protected:
    T                              mValue{};
    std::vector<ModifierComponent> mComponents;
};

} // namespace tacz::api::modifier
