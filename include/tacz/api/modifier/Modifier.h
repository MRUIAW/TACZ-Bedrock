#pragma once

#include <string>

namespace tacz::api::modifier {

// Mirrors com.tacz.guns.resource.pojo.data.attachment.Modifier.
// Arithmetic evaluation order matches TaCZ AttachmentPropertyManager.eval:
//   value = (defaultValue + sum(addend)) * max(1 + sum(percent), 0) * prod(max(multiplier, 0))
// followed by each non-empty Lua `function` script with globals x (current) and r (default), writing y.
struct Modifier {
    double      addend     = 0.0;
    double      percent    = 0.0;
    double      multiplier = 1.0;
    std::string function;
};

} // namespace tacz::api::modifier
