#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <string_view>
#include <vector>

// Game-independent logic of the self-drawn refit screen: rectangles in GUI units, hit testing,
// paging, the installable-attachment filter and ordering, and the open / auto-close decisions.
// The screen fills the plain structs from the game and draws the result.
namespace tacz::model::refit {

inline constexpr int SlotCount = 6;   // SCOPE..EXTENDED_MAG, the first six gun::AttachmentTypes
inline constexpr int PerPage = 8;     // Java INVENTORY_ATTACHMENT_SLOT_COUNT
inline constexpr int PendingTimeoutMs = 3000;

struct Rect {
    float x = 0, y = 0, w = 0, h = 0;
    bool contains(float px, float py) const { return px >= x && px < x + w && py >= y && py < y + h; }
    float right() const { return x + w; }
    float bottom() const { return y + h; }
    bool operator==(Rect const&) const = default;
};

struct Layout {
    Rect panel, title, message;
    Rect gunName;
    std::array<Rect, SlotCount> slotRows, unloadButtons;
    Rect listHeader;
    std::array<Rect, PerPage> listRows;
    Rect pageUp, pageDown, pageLabel;
};

namespace detail {
inline float clampf(float v, float lo, float hi) { return std::max(lo, std::min(v, hi)); }
}

// A centred panel that always fits inside the window; rows shrink with the available height.
inline Layout layout(float width, float height) {
    using detail::clampf;
    constexpr float Margin = 4, Pad = 6, TitleH = 10, MessageH = 10, Gap = 6, PagerW = 28, PagerLabelW = 24;
    constexpr float MaxW = 360, MaxH = 176, MaxSlotRow = 16, MaxListRow = 14;
    width = std::max(0.f, width); height = std::max(0.f, height);
    Layout l;
    float pw = clampf(width - 2 * Margin, 0, MaxW), ph = clampf(height - 2 * Margin, 0, MaxH);
    l.panel = {std::floor((width - pw) / 2), std::floor((height - ph) / 2), pw, ph};
    float x0 = l.panel.x + Pad, y0 = l.panel.y + Pad;
    float iw = std::max(0.f, pw - 2 * Pad), ih = std::max(0.f, ph - 2 * Pad);
    l.title = {x0, y0, iw, std::min(TitleH, ih)};
    float messageH = std::min(MessageH, std::max(0.f, ih - TitleH));
    l.message = {x0, y0 + ih - messageH, iw, messageH};
    float top = y0 + TitleH + 4, bottom = y0 + ih - MessageH - 4;
    float contentH = std::max(0.f, bottom - top);

    float leftW = std::floor(iw * 0.5f);
    float rightX = x0 + leftW + Gap, rightW = std::max(0.f, iw - leftW - Gap);
    l.gunName = {x0, top, leftW, std::min(10.f, contentH)};
    float rowsTop = top + 12;
    float slotH = std::floor(clampf((contentH - 12) / SlotCount, 0, MaxSlotRow));
    float unloadW = std::min(40.f, std::floor(leftW * 0.3f));
    for (int i = 0; i < SlotCount; ++i) {
        l.slotRows[i] = {x0, rowsTop + slotH * i, leftW, std::max(0.f, slotH - 1)};
        auto const& r = l.slotRows[i];
        l.unloadButtons[i] = {r.right() - unloadW - 1, r.y + 1, unloadW, std::max(0.f, r.h - 2)};
    }

    l.listHeader = {rightX, top, rightW, std::min(10.f, contentH)};
    float listH = std::max(0.f, bottom - rowsTop);
    float listRowH = std::floor(clampf(listH / PerPage, 0, MaxListRow));
    for (int i = 0; i < PerPage; ++i) l.listRows[i] = {rightX, rowsTop + listRowH * i, rightW, std::max(0.f, listRowH - 1)};
    // The pager overlays the right end of the header row; the header text yields to it only while it shows.
    float pagerW = std::min(PagerW, std::floor(rightW / 5)), labelW = std::min(PagerLabelW, std::floor(rightW / 5));
    float pagerH = l.listHeader.h;
    l.pageDown = {rightX + rightW - pagerW, top, pagerW, pagerH};
    l.pageUp = {l.pageDown.x - pagerW - 1, top, pagerW, pagerH};
    l.pageLabel = {l.pageUp.x - labelW - 1, top, labelW, pagerH};
    return l;
}

inline int pageCount(int total) { return std::max(1, (std::max(0, total) + PerPage - 1) / PerPage); }
inline int clampPage(int page, int total) { return std::clamp(page, 0, pageCount(total) - 1); }
inline int pageBegin(int page, int total) { return clampPage(page, total) * PerPage; }
inline int pageSize(int page, int total) {
    return std::clamp(std::max(0, total) - pageBegin(page, total), 0, PerPage);
}

enum class HitKind { None, Slot, Unload, Entry, PageUp, PageDown };
struct Hit {
    HitKind kind = HitKind::None;
    int index = -1; // slot, or row on the current page
    bool operator==(Hit const&) const = default;
};
struct HitState {
    std::array<bool, SlotCount> allowed{}, installed{};
    int page = 0, total = 0; // total = installable entries for the selected slot
};

inline Hit hit(Layout const& l, HitState const& s, float x, float y) {
    for (int i = 0; i < SlotCount; ++i)
        if (s.allowed[i] && s.installed[i] && l.unloadButtons[i].contains(x, y)) return {HitKind::Unload, i};
    for (int i = 0; i < SlotCount; ++i)
        if (s.allowed[i] && l.slotRows[i].contains(x, y)) return {HitKind::Slot, i};
    int page = clampPage(s.page, s.total), rows = pageSize(page, s.total);
    for (int i = 0; i < rows; ++i)
        if (l.listRows[i].contains(x, y)) return {HitKind::Entry, i};
    if (pageCount(s.total) > 1) {
        if (page > 0 && l.pageUp.contains(x, y)) return {HitKind::PageUp, -1};
        if (page + 1 < pageCount(s.total) && l.pageDown.contains(x, y)) return {HitKind::PageDown, -1};
    }
    return {};
}

// One inventory stack as the screen reads it. `allowed` is gun::allowAttachment for the gun and the
// stack's attachment id; `type` is the gun::AttachmentTypes constant (e.g. "SCOPE") of that attachment.
struct InventoryEntry {
    int slot = -1;
    int count = 0;
    bool isAttachment = false;
    std::string type;
    bool allowed = false;
    int sort = 0;
    std::string name;
};

inline bool installable(InventoryEntry const& e, std::string_view selectedType, int gunSlot) {
    return e.isAttachment && e.count == 1 && e.allowed && e.slot >= 0 && e.slot != gunSlot && e.type == selectedType;
}

// Ordered by AttachmentIndexData::sort, then name; equal keys keep inventory order.
inline std::vector<InventoryEntry> installableList(std::vector<InventoryEntry> const& all, std::string_view selectedType, int gunSlot) {
    std::vector<InventoryEntry> out;
    for (auto const& e : all) if (installable(e, selectedType, gunSlot)) out.push_back(e);
    std::stable_sort(out.begin(), out.end(), [](InventoryEntry const& a, InventoryEntry const& b) {
        return a.sort != b.sort ? a.sort < b.sort : a.name < b.name;
    });
    return out;
}

// Shortens `text` with "..." until measure(text) <= maxWidth. Cuts on UTF-8 code point boundaries.
template <class Measure>
std::string fitText(std::string text, float maxWidth, Measure measure) {
    if (measure(text) <= maxWidth) return text;
    constexpr std::string_view Ellipsis = "...";
    while (!text.empty()) {
        while (!text.empty() && (static_cast<unsigned char>(text.back()) & 0xC0) == 0x80) text.pop_back();
        if (!text.empty()) text.pop_back();
        if (measure(text + std::string(Ellipsis)) <= maxWidth) return text + std::string(Ellipsis);
    }
    return measure(std::string(Ellipsis)) <= maxWidth ? std::string(Ellipsis) : std::string();
}

enum class OpenRefusal { None, NoPlayer, NotHud, Spectator, NoGun, Locked, Charging };
struct OpenInputs {
    bool player = false, hud = false, spectator = false, gun = false, locked = false, charging = false;
};
inline OpenRefusal openRefusal(OpenInputs const& in) {
    if (!in.player) return OpenRefusal::NoPlayer;
    if (!in.hud) return OpenRefusal::NotHud;
    if (in.spectator) return OpenRefusal::Spectator;
    if (!in.gun) return OpenRefusal::NoGun;
    if (in.locked) return OpenRefusal::Locked;
    if (in.charging) return OpenRefusal::Charging;
    return OpenRefusal::None;
}
inline char const* openRefusalName(OpenRefusal r) {
    switch (r) {
    case OpenRefusal::NoPlayer: return "no-player";
    case OpenRefusal::NotHud: return "not-hud";
    case OpenRefusal::Spectator: return "spectator";
    case OpenRefusal::NoGun: return "no-gun";
    case OpenRefusal::Locked: return "locked";
    case OpenRefusal::Charging: return "charging";
    default: return "none";
    }
}

enum class CloseReason { None, PlayerGone, Dead, SlotChanged, GunChanged };
struct CloseInputs {
    bool player = true, alive = true, gun = true;
    int openedSlot = -1, slot = -1;
    bool sameGun = true;
};
inline CloseReason closeReason(CloseInputs const& in) {
    if (!in.player) return CloseReason::PlayerGone;
    if (!in.alive) return CloseReason::Dead;
    if (in.slot != in.openedSlot) return CloseReason::SlotChanged;
    if (!in.gun || !in.sameGun) return CloseReason::GunChanged;
    return CloseReason::None;
}
inline char const* closeReasonName(CloseReason r) {
    switch (r) {
    case CloseReason::PlayerGone: return "player-gone";
    case CloseReason::Dead: return "dead";
    case CloseReason::SlotChanged: return "slot-changed";
    case CloseReason::GunChanged: return "gun-changed";
    default: return "none";
    }
}

} // namespace tacz::model::refit
