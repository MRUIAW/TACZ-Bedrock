#pragma once

#include "gun/AttachmentRules.h"
#include <map>
#include <unordered_set>

namespace tacz::gun {

using AttachmentTagTable = std::map<std::string, std::vector<std::string>>;
// nullopt: no selected adapter; bool: selected adapter's authoritative result.
using AdapterAllow = std::function<std::optional<bool>(std::string_view, std::string_view, std::string_view)>;
struct AttachmentExpansionLimits {
    size_t maxDepth = 64;
    size_t maxEntries = 4096;
};

inline bool allowAttachmentType(AllowedAttachmentTypes const* allowed, std::string_view type) {
    if (!allowed) return false;
    for (auto const& names : AttachmentTypes) {
        if (type != names.constant) continue;
        for (auto const& raw : *allowed)
            if (raw && (*raw == names.constant || *raw == names.serialized)) return true;
    }
    return false;
}

inline std::optional<std::string> attachmentAllowKey(std::string_view gunId) {
    auto id = parseAttachmentId(gunId);
    if (!id) return std::nullopt;
    auto colon = id->find(':');
    return id->substr(0, colon + 1) + "allow_attachments/" + id->substr(colon + 1);
}

inline bool allowAttachment(std::string_view gunId, std::string_view attachmentId, std::string_view type,
                            AttachmentTagTable const& tags, AllowedAttachmentTypes const* allowed,
                            AdapterAllow const& adapterAllow = {}, AttachmentExpansionLimits limits = {}) {
    if (type == "NONE" || !allowAttachmentType(allowed, type)) return false;
    auto gun = parseAttachmentId(gunId), attachment = parseAttachmentId(attachmentId);
    if (!gun || !attachment) return false;
    if (adapterAllow) {
        auto answer = adapterAllow(*gun, type, *attachment);
        if (answer) return *answer;
    }
    // The manager only creates gun roots for a nonempty suffix (path length > 18).
    if (gun->back() == ':') return false;
    auto root = tags.find(*attachmentAllowKey(*gun));
    if (root == tags.end()) return false;
    struct Frame { std::vector<std::string> const* entries; size_t index, depth; };
    std::vector<Frame> pending{{&root->second, 0, 0}};
    std::unordered_set<std::string> visited;
    size_t examined = 0;
    bool matched = false;
    while (!pending.empty()) {
        auto& frame = pending.back();
        if (frame.index == frame.entries->size()) { pending.pop_back(); continue; }
        if (examined == limits.maxEntries) return false; // Whole query fails closed.
        ++examined;
        auto const& entry = (*frame.entries)[frame.index++];
        if (!entry.starts_with('#')) {
            auto id = parseAttachmentId(entry);
            if (id && *id == *attachment) matched = true;
            continue;
        }
        auto tag = parseAttachmentId(std::string_view(entry).substr(1));
        if (!tag || !visited.insert(*tag).second) continue;
        auto child = tags.find(*tag);
        // Reserved gun roots belong to a separate Java map, never ordinary tags.
        auto path = std::string_view(*tag).substr(tag->find(':') + 1);
        if ((path.starts_with("allow_attachments/") && path.size() > 18) || child == tags.end() || child->second.empty()) continue;
        if (frame.depth == limits.maxDepth) return false;
        pending.push_back({&child->second, 0, frame.depth + 1});
    }
    return matched;
}

} // namespace tacz::gun
