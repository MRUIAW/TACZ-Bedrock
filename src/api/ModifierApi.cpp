#include "api/BuiltInModifiers.h"
#include "api/ModifierRegistryInternal.h"
#include "tacz/api/modifier/AttachmentPropertyManager.h"
#include "tacz/api/modifier/ParameterizedCache.h"

#include <algorithm>
#include <cmath>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

#include "gun/AttachmentEffects.h"
#include "lua/ModifierScript.h"

namespace tacz::api::modifier {

namespace {

std::mutex gModifierMutex;
bool       gBuiltInsInitialized = false;
std::vector<std::pair<std::string, std::shared_ptr<IAttachmentModifierBase>>> gModifiers;
std::uint64_t gModifierGeneration = 0;

// Call under gModifierMutex. Ensures the 17 Java built-in modifiers are registered in Java order.
void ensureBuiltInsLocked() {
    if (gBuiltInsInitialized) return;
    gBuiltInsInitialized = true;
    gModifiers           = internal::createBuiltInModifiers();
}

// Call under gModifierMutex. The stored key is the id at registration time.
auto findModifier(std::string_view id) {
    return std::find_if(gModifiers.begin(), gModifiers.end(), [id](auto const& entry) { return entry.first == id; });
}

::tacz::gun::StaticModifier toStaticModifier(Modifier const& m) {
    ::tacz::gun::StaticModifier s;
    s.addend     = m.addend;
    s.percent    = m.percent;
    s.multiplier = m.multiplier;
    s.scripted   = !m.function.empty();
    s.function   = m.function;
    return s;
}

} // namespace

namespace detail {

double evalModifierScripts(
    double                          currentValue,
    double                          defaultValue,
    std::vector<std::string> const& scripts
) {
    double value = currentValue;
    for (auto const& script : scripts) {
        if (!script.empty()) {
            value = ::tacz::lua::evalModifierScript(script, value, defaultValue);
        }
    }
    return std::isfinite(value) ? value : defaultValue;
}

} // namespace detail

void AttachmentPropertyManager::registerModifier(std::shared_ptr<IAttachmentModifierBase> modifier) {
    if (!modifier) return;
    std::string id = modifier->getId();
    if (id.empty()) return;
    std::lock_guard lock(gModifierMutex);
    ensureBuiltInsLocked();
    auto it = findModifier(id);
    if (it == gModifiers.end()) gModifiers.emplace_back(std::move(id), std::move(modifier));
    else it->second.swap(modifier);
    ++gModifierGeneration;
}

bool AttachmentPropertyManager::unregisterModifier(std::string_view id) {
    std::shared_ptr<IAttachmentModifierBase> removed;
    std::lock_guard lock(gModifierMutex);
    ensureBuiltInsLocked();
    auto it = findModifier(id);
    ++gModifierGeneration;
    if (it == gModifiers.end()) return false;
    removed = std::move(it->second);
    gModifiers.erase(it);
    return true;
}

std::shared_ptr<IAttachmentModifierBase> AttachmentPropertyManager::getModifier(std::string_view id) {
    std::lock_guard lock(gModifierMutex);
    ensureBuiltInsLocked();
    auto it = findModifier(id);
    return it == gModifiers.end() ? nullptr : it->second;
}

std::vector<std::pair<std::string, std::shared_ptr<IAttachmentModifierBase>>> AttachmentPropertyManager::getModifiers() {
    std::lock_guard lock(gModifierMutex);
    ensureBuiltInsLocked();
    return gModifiers;
}

std::vector<std::shared_ptr<IAttachmentModifierBase>> AttachmentPropertyManager::getAllModifiers() {
    std::lock_guard lock(gModifierMutex);
    ensureBuiltInsLocked();
    std::vector<std::shared_ptr<IAttachmentModifierBase>> result;
    result.reserve(gModifiers.size());
    for (auto const& [_, mod] : gModifiers) {
        result.push_back(mod);
    }
    return result;
}

std::uint64_t internal::modifierRegistryGeneration() {
    std::lock_guard lock(gModifierMutex);
    ensureBuiltInsLocked();
    return gModifierGeneration;
}

double AttachmentPropertyManager::eval(std::vector<Modifier> const& modifiers, double defaultValue) {
    if (modifiers.empty()) return defaultValue;
    std::vector<::tacz::gun::StaticModifier> converted;
    converted.reserve(modifiers.size());
    for (auto const& m : modifiers) {
        converted.push_back(toStaticModifier(m));
    }
    return ::tacz::gun::evaluateModifiers(defaultValue, converted);
}

double AttachmentPropertyManager::eval(Modifier const& modifier, double defaultValue) {
    return eval(std::vector<Modifier>{modifier}, defaultValue);
}

bool AttachmentPropertyManager::eval(std::vector<bool> const& modified, bool defaultValue) {
    if (defaultValue) {
        return std::all_of(modified.begin(), modified.end(), [](bool v) { return v; });
    }
    return std::any_of(modified.begin(), modified.end(), [](bool v) { return v; });
}

double AttachmentPropertyManager::functionEval(double value, double defaultValue, std::string_view script) {
    if (script.empty()) return value;
    double const out = ::tacz::lua::evalModifierScript(script, value, defaultValue);
    return std::isfinite(out) ? out : value;
}

} // namespace tacz::api::modifier
