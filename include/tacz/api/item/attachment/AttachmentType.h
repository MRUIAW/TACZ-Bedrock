#pragma once

#include <cstdint>
#include <string_view>

namespace tacz::api::item::attachment {

// Mirrors com.tacz.guns.api.item.attachment.AttachmentType.
enum class AttachmentType : uint8_t {
    NONE         = 0,
    SCOPE        = 1,
    MUZZLE       = 2,
    STOCK        = 3,
    GRIP         = 4,
    LASER        = 5,
    EXTENDED_MAG = 6,
};

[[nodiscard]] inline constexpr std::string_view attachmentTypeToName(AttachmentType type) noexcept {
    switch (type) {
    case AttachmentType::SCOPE:
        return "scope";
    case AttachmentType::MUZZLE:
        return "muzzle";
    case AttachmentType::STOCK:
        return "stock";
    case AttachmentType::GRIP:
        return "grip";
    case AttachmentType::LASER:
        return "laser";
    case AttachmentType::EXTENDED_MAG:
        return "extended_mag";
    default:
        return "none";
    }
}

[[nodiscard]] inline constexpr std::string_view attachmentTypeToTagSuffix(AttachmentType type) noexcept {
    switch (type) {
    case AttachmentType::SCOPE:
        return "SCOPE";
    case AttachmentType::MUZZLE:
        return "MUZZLE";
    case AttachmentType::STOCK:
        return "STOCK";
    case AttachmentType::GRIP:
        return "GRIP";
    case AttachmentType::LASER:
        return "LASER";
    case AttachmentType::EXTENDED_MAG:
        return "EXTENDED_MAG";
    default:
        return "NONE";
    }
}

[[nodiscard]] inline constexpr AttachmentType attachmentTypeFromName(std::string_view name) noexcept {
    if (name == "scope" || name == "SCOPE") return AttachmentType::SCOPE;
    if (name == "muzzle" || name == "MUZZLE") return AttachmentType::MUZZLE;
    if (name == "stock" || name == "STOCK") return AttachmentType::STOCK;
    if (name == "grip" || name == "GRIP") return AttachmentType::GRIP;
    if (name == "laser" || name == "LASER") return AttachmentType::LASER;
    if (name == "extended_mag" || name == "EXTENDED_MAG") return AttachmentType::EXTENDED_MAG;
    return AttachmentType::NONE;
}

} // namespace tacz::api::item::attachment

namespace tacz::api::item {
using attachment::AttachmentType;
using attachment::attachmentTypeFromName;
using attachment::attachmentTypeToName;
} // namespace tacz::api::item
