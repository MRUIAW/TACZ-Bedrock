#include <doctest/doctest.h>
#include "model/RefitScreenModel.h"

using namespace tacz::model::refit;

namespace {
bool inside(Rect const& inner, Rect const& outer) {
    return inner.w <= 0 || inner.h <= 0 || (inner.x >= outer.x && inner.y >= outer.y && inner.right() <= outer.right() && inner.bottom() <= outer.bottom());
}
bool overlap(Rect const& a, Rect const& b) {
    return a.w > 0 && a.h > 0 && b.w > 0 && b.h > 0 && a.x < b.right() && b.x < a.right() && a.y < b.bottom() && b.y < a.bottom();
}
void checkFits(Layout const& l, float w, float h) {
    CAPTURE(w);
    CAPTURE(h);
    CHECK(inside(l.panel, {0, 0, w, h}));
    for (auto const& r : l.slotRows) CHECK(inside(r, l.panel));
    for (auto const& r : l.unloadButtons) CHECK(inside(r, l.panel));
    for (auto const& r : l.listRows) CHECK(inside(r, l.panel));
    for (auto const* r : {&l.title, &l.message, &l.gunName, &l.listHeader, &l.pageUp, &l.pageDown, &l.pageLabel}) CHECK(inside(*r, l.panel));
    for (int i = 0; i < SlotCount; ++i) CHECK(inside(l.unloadButtons[i], l.slotRows[i]));
    for (int i = 1; i < SlotCount; ++i) CHECK_FALSE(overlap(l.slotRows[i - 1], l.slotRows[i]));
    for (int i = 1; i < PerPage; ++i) CHECK_FALSE(overlap(l.listRows[i - 1], l.listRows[i]));
    CHECK_FALSE(overlap(l.slotRows[0], l.listRows[0]));
    CHECK_FALSE(overlap(l.pageUp, l.pageDown));
    CHECK_FALSE(overlap(l.listRows[PerPage - 1], l.pageUp));
}
InventoryEntry entry(int slot, std::string type, int sort, std::string name, bool allowed = true, int count = 1) {
    return {slot, count, true, std::move(type), allowed, sort, std::move(name)};
}
}

TEST_CASE("refit layout fits every window size") {
    for (auto [w, h] : {std::pair{427.f, 240.f}, {854.f, 480.f}, {1920.f, 1080.f}, {320.f, 180.f}, {240.f, 135.f}, {160.f, 90.f}, {60.f, 40.f}, {8.f, 8.f}, {0.f, 0.f}}) {
        auto l = layout(w, h);
        checkFits(l, w, h);
    }
}

TEST_CASE("refit layout is centred and capped on a large window") {
    auto l = layout(1920, 1080);
    CHECK(l.panel.w <= 360);
    CHECK(l.panel.h <= 176);
    CHECK(l.panel.x + l.panel.w / 2 == doctest::Approx(960).epsilon(0.01));
    CHECK(l.panel.y + l.panel.h / 2 == doctest::Approx(540).epsilon(0.01));
    CHECK(l.slotRows[0].h > 8);
    CHECK(l.listRows[0].h > 8);
}

TEST_CASE("refit layout shrinks on a small window and keeps rows usable") {
    auto small = layout(240, 135), large = layout(854, 480);
    CHECK(small.panel.w < large.panel.w);
    CHECK(small.panel.h < large.panel.h);
    CHECK(small.slotRows[0].h >= 8);
    CHECK(small.listRows[0].h >= 8);
    CHECK(small.slotRows[0].h <= large.slotRows[0].h);
}

TEST_CASE("refit layout degenerate sizes yield no clickable rows") {
    auto l = layout(0, 0);
    for (auto const& r : l.slotRows) CHECK_FALSE(r.contains(0, 0));
    auto negative = layout(-5, -5);
    CHECK(negative.panel.w == 0);
}

TEST_CASE("refit paging boundaries") {
    CHECK(pageCount(0) == 1);
    CHECK(pageCount(1) == 1);
    CHECK(pageCount(8) == 1);
    CHECK(pageCount(9) == 2);
    CHECK(pageCount(16) == 2);
    CHECK(pageCount(17) == 3);
    CHECK(pageCount(-3) == 1);
    CHECK(clampPage(-1, 20) == 0);
    CHECK(clampPage(5, 20) == 2);
    CHECK(clampPage(1, 0) == 0);
    CHECK(pageBegin(1, 20) == 8);
    CHECK(pageSize(0, 20) == 8);
    CHECK(pageSize(2, 20) == 4);
    CHECK(pageSize(9, 20) == 4); // a stale page clamps to the last one
    CHECK(pageSize(0, 0) == 0);
    CHECK(pageSize(0, 3) == 3);
    CHECK(pageSize(1, 16) == 8);
}

TEST_CASE("refit hit testing: slots, unload, entries and pager") {
    auto l = layout(854, 480);
    HitState s;
    s.allowed = {true, true, true, true, false, true};
    s.installed = {true, false, true, false, true, false};
    s.page = 0; s.total = 20;
    auto center = [](Rect const& r) { return std::pair{r.x + r.w / 2, r.y + r.h / 2}; };

    auto [sx, sy] = center(l.slotRows[1]);
    CHECK(hit(l, s, sx, sy) == Hit{HitKind::Slot, 1});
    // unload sits inside the row and wins over the row
    auto [ux, uy] = center(l.unloadButtons[0]);
    CHECK(hit(l, s, ux, uy) == Hit{HitKind::Unload, 0});
    // nothing installed: the same spot selects the row
    auto [nx, ny] = center(l.unloadButtons[1]);
    CHECK(hit(l, s, nx, ny) == Hit{HitKind::Slot, 1});
    // disallowed slot: neither row nor unload
    auto [dx, dy] = center(l.slotRows[4]);
    CHECK(hit(l, s, dx, dy).kind == HitKind::None);
    auto [dux, duy] = center(l.unloadButtons[4]);
    CHECK(hit(l, s, dux, duy).kind == HitKind::None);

    auto [ex, ey] = center(l.listRows[7]);
    CHECK(hit(l, s, ex, ey) == Hit{HitKind::Entry, 7});
    s.page = 2; // 4 entries on the last page
    auto [e3x, e3y] = center(l.listRows[3]);
    CHECK(hit(l, s, e3x, e3y) == Hit{HitKind::Entry, 3});
    auto [e4x, e4y] = center(l.listRows[4]);
    CHECK(hit(l, s, e4x, e4y).kind == HitKind::None);

    auto [pdx, pdy] = center(l.pageDown);
    CHECK(hit(l, s, pdx, pdy).kind == HitKind::None); // already on the last page
    auto [pux, puy] = center(l.pageUp);
    CHECK(hit(l, s, pux, puy).kind == HitKind::PageUp);
    s.page = 0;
    CHECK(hit(l, s, pux, puy).kind == HitKind::None); // first page has no up
    CHECK(hit(l, s, pdx, pdy).kind == HitKind::PageDown);
    s.total = 5;
    CHECK(hit(l, s, pdx, pdy).kind == HitKind::None); // one page: no pager at all
    CHECK(hit(l, s, -10, -10).kind == HitKind::None);
}

TEST_CASE("refit rectangles use a half-open range") {
    Rect r{10, 10, 5, 5};
    CHECK(r.contains(10, 10));
    CHECK(r.contains(14.9f, 14.9f));
    CHECK_FALSE(r.contains(15, 12));
    CHECK_FALSE(r.contains(12, 15));
    CHECK_FALSE(r.contains(9.9f, 12));
}

TEST_CASE("refit installable filter") {
    CHECK(installable(entry(10, "SCOPE", 0, "a"), "SCOPE", 2));
    CHECK_FALSE(installable(entry(10, "MUZZLE", 0, "a"), "SCOPE", 2));
    CHECK_FALSE(installable(entry(10, "SCOPE", 0, "a", false), "SCOPE", 2));
    CHECK_FALSE(installable(entry(10, "SCOPE", 0, "a", true, 2), "SCOPE", 2));
    CHECK_FALSE(installable(entry(10, "SCOPE", 0, "a", true, 0), "SCOPE", 2));
    CHECK_FALSE(installable(entry(2, "SCOPE", 0, "a"), "SCOPE", 2)); // the gun's own slot
    CHECK_FALSE(installable(entry(-1, "SCOPE", 0, "a"), "SCOPE", 2));
    auto notAttachment = entry(10, "SCOPE", 0, "a");
    notAttachment.isAttachment = false;
    CHECK_FALSE(installable(notAttachment, "SCOPE", 2));
}

TEST_CASE("refit list is filtered and ordered by sort then name, stably") {
    std::vector<InventoryEntry> all{
        entry(5, "SCOPE", 2, "Beta"),
        entry(6, "SCOPE", 1, "Zulu"),
        entry(7, "MUZZLE", 0, "Ignored"),
        entry(8, "SCOPE", 1, "Alpha"),
        entry(9, "SCOPE", 1, "Alpha"), // equal key: stays after slot 8
        entry(10, "SCOPE", 0, "Locked", false),
        entry(11, "SCOPE", 0, "Stack", true, 3),
        entry(12, "SCOPE", 1, "Alpha"),
    };
    auto list = installableList(all, "SCOPE", 0);
    REQUIRE(list.size() == 5);
    CHECK(list[0].slot == 8);
    CHECK(list[1].slot == 9);
    CHECK(list[2].slot == 12);
    CHECK(list[3].slot == 6);
    CHECK(list[4].slot == 5);
    CHECK(installableList(all, "GRIP", 0).empty());
    CHECK(installableList({}, "SCOPE", 0).empty());
}

TEST_CASE("refit fitText truncates on code point boundaries") {
    auto narrow = [](std::string const& s) {
        float n = 0;
        for (unsigned char c : s) if ((c & 0xC0) != 0x80) n += 1;
        return n;
    };
    CHECK(fitText("short", 10, narrow) == "short");
    CHECK(fitText("abcdefghij", 8, narrow) == "abcde...");
    CHECK(fitText("abc", 2, narrow) == "");
    CHECK(fitText("abcdef", 3, narrow) == "...");
    auto cut = fitText("\xE6\x89\xA9\xE5\xAE\xB9\xE5\xBC\xB9\xE5\x8C\xA3\xE5\xAE\xB9\xE9\x87\x8F", 5, narrow); // 6 CJK characters
    CHECK(cut == "\xE6\x89\xA9\xE5\xAE\xB9...");
    CHECK(narrow(cut) == 5);
}

TEST_CASE("refit open decision order") {
    OpenInputs in;
    CHECK(openRefusal(in) == OpenRefusal::NoPlayer);
    in.player = true;
    CHECK(openRefusal(in) == OpenRefusal::NotHud);
    in.hud = true; in.spectator = true;
    CHECK(openRefusal(in) == OpenRefusal::Spectator);
    in.spectator = false;
    CHECK(openRefusal(in) == OpenRefusal::NoGun);
    in.gun = true; in.locked = true;
    CHECK(openRefusal(in) == OpenRefusal::Locked);
    in.locked = false; in.charging = true;
    CHECK(openRefusal(in) == OpenRefusal::Charging);
    in.charging = false;
    CHECK(openRefusal(in) == OpenRefusal::None);
    CHECK(std::string(openRefusalName(OpenRefusal::NoGun)) == "no-gun");
}

TEST_CASE("refit auto close decision") {
    CloseInputs in;
    in.openedSlot = in.slot = 3;
    CHECK(closeReason(in) == CloseReason::None);
    auto gone = in; gone.player = false;
    CHECK(closeReason(gone) == CloseReason::PlayerGone);
    auto dead = in; dead.alive = false;
    CHECK(closeReason(dead) == CloseReason::Dead);
    auto moved = in; moved.slot = 4;
    CHECK(closeReason(moved) == CloseReason::SlotChanged);
    auto swapped = in; swapped.sameGun = false;
    CHECK(closeReason(swapped) == CloseReason::GunChanged);
    auto empty = in; empty.gun = false;
    CHECK(closeReason(empty) == CloseReason::GunChanged);
    CHECK(std::string(closeReasonName(CloseReason::Dead)) == "dead");
}
