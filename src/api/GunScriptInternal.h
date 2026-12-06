#pragma once

#include <functional>
#include <optional>
#include <string>

#include "tacz/api/item/IGun.h"

class Actor;
class ItemStackBase;

// The gun script step of IGun.modifyProperty (ModernKineticGunItem.modifyProperty), installed by the
// server gameplay layer, which owns the Lua VM and the shooter data.
namespace tacz::api::item::internal {

// Returns nullopt when the shooter has no script state or the script has no such function (or it failed).
using PropertyScriptHook = std::function<std::optional<IGun::PropertyValue>(
    Actor& shooter, ItemStackBase const& gun, std::string const& method, std::string const& id, IGun::PropertyValue value)>;
void setPropertyScriptHook(PropertyScriptHook hook);

} // namespace tacz::api::item::internal
