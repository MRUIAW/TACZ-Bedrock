#pragma once

#include <compare>
#include <functional>
#include <optional>
#include <string>
#include <string_view>

namespace tacz::api {

// Public counterpart of Minecraft Java's ResourceLocation ("namespace:path").
struct ResourceLocation {
    std::string ns;
    std::string path;

    static constexpr std::string_view DefaultNamespace = "minecraft";

    ResourceLocation() = default;
    ResourceLocation(std::string namespace_, std::string path_)
    : ns(std::move(namespace_)),
      path(std::move(path_)) {}

    [[nodiscard]] static std::optional<ResourceLocation> parse(std::string_view text) {
        ResourceLocation id;
        auto const       colon = text.find(':');
        if (colon == std::string_view::npos) {
            id.ns   = DefaultNamespace;
            id.path = text;
        } else {
            id.ns   = text.substr(0, colon);
            id.path = text.substr(colon + 1);
        }
        if (id.ns.empty() || id.path.empty()) return std::nullopt;
        for (char c : id.ns) {
            if (!validNamespaceChar(c)) return std::nullopt;
        }
        for (char c : id.path) {
            if (!validPathChar(c)) return std::nullopt;
        }
        return id;
    }

    [[nodiscard]] std::string const& getNamespace() const noexcept { return ns; }
    [[nodiscard]] std::string const& getPath() const noexcept { return path; }
    [[nodiscard]] std::string        toString() const { return ns + ':' + path; }
    [[nodiscard]] bool               empty() const noexcept { return ns.empty() || path.empty(); }

    auto operator<=>(ResourceLocation const&) const = default;

private:
    static constexpr bool validNamespaceChar(char c) noexcept {
        return c == '_' || c == '-' || c == '.' || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9');
    }
    static constexpr bool validPathChar(char c) noexcept { return validNamespaceChar(c) || c == '/'; }
};

} // namespace tacz::api

template <>
struct std::hash<tacz::api::ResourceLocation> {
    size_t operator()(tacz::api::ResourceLocation const& id) const noexcept {
        return std::hash<std::string>{}(id.ns) * 31 + std::hash<std::string>{}(id.path);
    }
};
