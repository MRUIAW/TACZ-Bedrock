#pragma once
#include "pack/GunPackLoader.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <span>
#include <type_traits>
namespace tacz::pack {
// SDK IntTag/ByteTag only convert to integral types. Variant -> double silently
// returns 0 for them; read the concrete tag's scalar field instead.
template<class NumericTag> int tooltipTagInteger(NumericTag const& tag) {
    if constexpr (std::is_integral_v<std::remove_cvref_t<decltype(tag.data)>>) return static_cast<int>(tag.data);
    else {
        double n=tag.data;
        if (std::isnan(n)) return 0;
        return static_cast<int>(std::clamp(std::floor(n),double(std::numeric_limits<int>::min()),double(std::numeric_limits<int>::max())));
    }
}
inline constexpr std::string_view AmmoIconMarker="§r§0§r"; // formatting only; reserves no visible glyph
struct TooltipState {
    int ammo=0;
    bool chamber=false;
    std::optional<FireMode> mode;
    unsigned hideFlags=0;
    std::optional<int> dummy;
    std::optional<int> capacity; // effective attachment capacity, excluding chamber
    bool attachmentShift=false; // existing client input path; false for static callers
    std::optional<int> laserColor; // attachment stack's "LaserColor" IntTag; absent = display default
};
struct ItemTooltip {
    std::vector<std::string> lines;
    std::optional<std::string> ammoIcon;
    std::string text() const;
};
// Java lays out 16 gun icons per row, with no total cap. Bedrock's text
// adaptation bounds the names to one Java row, then states the omitted count.
inline constexpr size_t AttachmentGunNameLimit=16;
struct AttachmentTooltipVariants {
    std::string collapsed,expanded;
    std::string const& select(bool shift) const { return shift ? expanded : collapsed; }
};
struct SupportedGunIcon {
    ResourceId id;
    std::optional<std::string> icon;
    bool operator==(SupportedGunIcon const&) const = default;
};
struct AttachmentRichTooltip {
    std::vector<std::string> upperLines;
    std::string shiftHint;
    std::optional<std::string> supportBanner;
    std::vector<SupportedGunIcon> supportedGuns;
    std::vector<std::string> lowerLines;

    // Flatten the text sections for native hover content and its cache key.
    std::vector<std::string> textLines(bool shift) const;
    bool operator==(AttachmentRichTooltip const&) const = default;
};
std::vector<std::string> tooltipLines(std::string_view text);
std::string tooltipIdentityMarker(std::string_view id);
std::optional<ResourceId> decodeTooltipIdentityMarker(std::string_view text);
ItemTooltip buildItemTooltip(GunPackRegistry const&,ItemIdentity const&,std::string const& locale,
    TooltipState const& state={},std::string const& customName={});
std::vector<SupportedGunIcon> buildSupportedGunIcons(GunPackRegistry const&,ResourceId const&);
AttachmentRichTooltip buildAttachmentTooltip(GunPackRegistry const&,ResourceId const&,std::string const& locale,
    TooltipState const& state={},std::string const& customName={},std::span<std::string const> lore={},
    bool includeSupportedGuns=true);
std::optional<int> tooltipAmmoIconLine(std::string_view drawn,std::string_view built);
}
