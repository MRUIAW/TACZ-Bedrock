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
};

} // namespace tacz::api::modifier
