#pragma once

#include <any>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "tacz/api/modifier/CacheValue.h"
#include "tacz/api/modifier/JsonProperty.h"

class ItemStackBase;

namespace tacz::api::modifier {

// Mirrors com.tacz.guns.api.modifier.IAttachmentModifier.DiagramsData.
struct DiagramsData {
    double      defaultPercent  = 0.0;
    double      modifierPercent = 0.0;
    double      modifier        = 0.0;
    std::string titleKey;
    std::string positivelyString;
    std::string negativeString;
    std::string defaultString;
    bool        positivelyBetter = true;
};

// Non-template base for AttachmentPropertyManager registry storage.
class IAttachmentModifierBase {
public:
    virtual ~IAttachmentModifierBase() = default;

    [[nodiscard]] virtual std::string              getId() const = 0;
    [[nodiscard]] virtual std::vector<std::string> getOptionalFields() const { return {}; }
    [[nodiscard]] virtual std::string              getDiagramsTitleKey() const { return {}; }

    // Type-erased AttachmentCacheProperty.eval steps, implemented by IAttachmentModifier<T, K>:
    // initCache, then readJson on every installed attachment's data that has the id or an optional
    // field, then eval with those values (skipped when there are none). The result is stored in
    // AttachmentCacheProperty::custom under getId().
    [[nodiscard]] virtual std::any initCacheErased(ItemStackBase const& /*gun*/) const { return {}; }
    virtual void evalErased(std::vector<std::string> const& /*attachmentJsons*/, std::any& /*cache*/) const {}
};

// Mirrors com.tacz.guns.api.modifier.IAttachmentModifier<T, K>.
template <typename T, typename K>
class IAttachmentModifier : public IAttachmentModifierBase {
public:
    using PropertyType = T;
    using CacheType    = K;

    [[nodiscard]] virtual std::shared_ptr<JsonProperty<T>> readJson(std::string_view json) const = 0;
    [[nodiscard]] virtual CacheValue<K>                    initCache(ItemStackBase const& gun) const = 0;
    virtual void eval(std::vector<T> const& modifiedValues, CacheValue<K>& cache) const = 0;

    [[nodiscard]] virtual std::vector<DiagramsData> getPropertyDiagramsData(
        ItemStackBase const& /*gun*/,
        CacheValue<K> const& /*cache*/
    ) const {
        return {};
    }

    [[nodiscard]] std::any initCacheErased(ItemStackBase const& gun) const final {
        return std::any(initCache(gun).getValue());
    }

    void evalErased(std::vector<std::string> const& attachmentJsons, std::any& cache) const final {
        std::vector<T> values;
        for (auto const& json : attachmentJsons) {
            if (auto property = readJson(json)) {
                property->initComponents();
                values.push_back(property->getValue());
            }
        }
        auto* current = std::any_cast<K>(&cache);
        if (values.empty() || !current) return;
        CacheValue<K> value(*current);
        eval(values, value);
        cache = std::any(value.getValue());
    }
};

} // namespace tacz::api::modifier
