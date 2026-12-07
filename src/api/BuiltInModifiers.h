#pragma once

#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "tacz/api/LogicalSide.h"
#include "tacz/api/item/FireMode.h"
#include "tacz/api/modifier/IAttachmentModifier.h"

class ItemStackBase;

namespace tacz::api::modifier::internal {

struct BuiltInEvalConfig {
    float damageBaseMultiplier      = 1.0f;
    float headShotBaseMultiplier    = 1.0f;
    float armorIgnoreBaseMultiplier = 1.0f;
    float globalBulletSpeedModifier = 2.0f;
    int   defaultFireSoundDistance  = 64;

    bool operator==(BuiltInEvalConfig const&) const = default;
};

struct BuiltInRuntimeHooks {
    item::FireMode    (*readFireMode)(ItemStackBase const& gunItem) = nullptr;
    BuiltInEvalConfig (*readConfig)(std::optional<LogicalSide> side) = nullptr;
};

// Wired by AttachmentCacheApi.cpp in tacz.dll; defaults to safe standalone values in tacz-tests.
void setBuiltInRuntimeHooks(BuiltInRuntimeHooks hooks) noexcept;

// Thread-local scoped override used by internal postChangeEvent / GunDiagram for side-specific config
// or client-predicted fireMode not yet written into the ItemStack's NBT.
class ScopedEvalContext {
public:
    ScopedEvalContext(std::optional<LogicalSide> side, std::optional<item::FireMode> fireMode);
    ~ScopedEvalContext();
    ScopedEvalContext(ScopedEvalContext const&)            = delete;
    ScopedEvalContext& operator=(ScopedEvalContext const&) = delete;

private:
    std::optional<LogicalSide>    mPrevSide;
    std::optional<item::FireMode> mPrevFireMode;
};

// Returns all 17 built-in modifiers in Java AttachmentPropertyManager.registerModifier() order.
[[nodiscard]] std::vector<std::pair<std::string, std::shared_ptr<IAttachmentModifierBase>>> createBuiltInModifiers();

} // namespace tacz::api::modifier::internal
