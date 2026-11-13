#include <doctest/doctest.h>
#include <memory>
#include <ostream>

#include "model/ArmSkinRules.h"

using namespace tacz::model;
namespace {
ArmSkinEvidence ready(bool slim = false) {
    return {true, true, false, true, true, true, false, true, false, 64, 64,
        slim ? SkinArmSize::Slim : SkinArmSize::Wide,
        slim ? "geometry.humanoid.customSlim" : "geometry.humanoid.custom", false};
}
}

TEST_CASE("Skin: matching requires current shared owner and exact full ID to agree") {
    auto a = std::make_shared<int>(1), b = std::make_shared<int>(2);
    auto sameOwner = [](auto const& first, auto const& second) {
        return !first.owner_before(second) && !second.owner_before(first);
    };
    auto alias = std::shared_ptr<int>(a, a.get());
    CHECK(armSkinAssociation(sameOwner(a, alias), true) == SkinAssociation::Match);
    CHECK(armSkinAssociation(sameOwner(b, alias), false) == SkinAssociation::Unrelated);
    CHECK(armSkinAssociation(sameOwner(b, alias), true) == SkinAssociation::Conflict);
    CHECK(armSkinAssociation(sameOwner(a, alias), false) == SkinAssociation::Conflict);
    // A still has a live owner after switching to B; that cannot authorize A for B.
    CHECK(armSkinAssociation(sameOwner(b, a), false) != SkinAssociation::Match);
    CHECK(armSkinAssociation(sameOwner(a, alias), true) == SkinAssociation::Match);
}

TEST_CASE("Skin: classic geometry determines width ignoring ASCII case and arm enum") {
    struct Case { std::string_view geometry; bool slim; };
    for (auto arm : {SkinArmSize::Slim, SkinArmSize::Wide, SkinArmSize::Count, SkinArmSize::Unknown}) {
        for (auto const& c : {
            Case{"geometry.humanoid.customSlim", true}, Case{"geometry.humanoid.customslim", true},
            Case{"geometry.humanoid.CUSTOMSLIM", true}, Case{"GEOMETRY.HUMANOID.CUSTOMSLIM", true},
            Case{"geometry.humanoid.custom", false}, Case{"geometry.humanoid.Custom", false}}) {
            CHECK(classicArmWidth(arm, c.geometry) == c.slim);
            CHECK(armEnumMismatch(arm, c.geometry) == (arm != (c.slim ? SkinArmSize::Slim : SkinArmSize::Wide)));
            auto e = ready(); e.arm = arm; e.geometry = c.geometry;
            CHECK(selectArmSkin(e).native);
            CHECK(selectArmSkin(e).slim == c.slim);
        }
        CHECK_FALSE(classicArmWidth(arm, ""));
        CHECK_FALSE(classicArmWidth(arm, "geometry.persona"));
        CHECK_FALSE(classicArmWidth(arm, "geometry.humanoid"));
    }
}

TEST_CASE("Skin: nonclassic names and unverified aliases always select default") {
    for (auto geometry : {"", "geometry.persona_imported-8", "geometry.humanoid", "geometry.humanoid.slim",
        "geometry.humanoid.customslim.extra", "geometry.humanoid.custom ", "geometry.custom.creature"}) {
        auto e = ready(); e.geometry = geometry;
        CHECK_FALSE(selectArmSkin(e).native);
        CHECK(std::string_view(selectArmSkin(e).reason) == "nonclassic-or-animated");
        CHECK_FALSE(armEnumMismatch(e.arm, geometry));
    }
}

TEST_CASE("Skin: observed lowercase slim geometry overrides Wide for each supported atlas") {
    for (auto size : {64u, 128u, 256u}) for (auto height : {size, 32u}) {
        auto e = ready(); e.arm = SkinArmSize::Wide; e.geometry = "geometry.humanoid.customslim";
        e.width = size; e.height = height;
        auto selection = selectArmSkin(e);
        CHECK(selection.slim);
        CHECK(selection.native == ((size == 64 || size == 128) && size == height));
        CHECK(armEnumMismatch(e.arm, e.geometry));
    }
}

TEST_CASE("Skin: every association geometry and texture gate fails closed independently") {
    auto good = ready();
    CHECK(selectArmSkin(good).native);
    for (auto flag : {&ArmSkinEvidence::associated, &ArmSkinEvidence::initialized,
        &ArmSkinEvidence::geometryPresent, &ArmSkinEvidence::valid, &ArmSkinEvidence::loaded,
        &ArmSkinEvidence::handle}) {
        auto bad = good; bad.*flag = false;
        CHECK_FALSE(selectArmSkin(bad).native);
        CHECK(armSkinRejection(bad) != nullptr);
    }
    for (auto flag : {&ArmSkinEvidence::loadingGeometry, &ArmSkinEvidence::missing,
        &ArmSkinEvidence::unsupported, &ArmSkinEvidence::dirty}) {
        auto bad = good; bad.*flag = true;
        CHECK_FALSE(selectArmSkin(bad).native);
    }
    for (auto arm : {SkinArmSize::Count, SkinArmSize::Unknown, static_cast<SkinArmSize>(255)}) {
        auto diagnosticOnly = good; diagnosticOnly.arm = arm;
        CHECK(selectArmSkin(diagnosticOnly).native);
        CHECK(armEnumMismatch(arm, diagnosticOnly.geometry));
    }
}

TEST_CASE("Skin: valid metadata cannot publish an old loaded texture during A B A replacement") {
    // Model the observed native ordering: updateSkin sets valid+dirty, while the previous
    // GPU handle can remain loaded until the separate frameUpdate replacement.
    auto a = ready();
    REQUIRE(selectArmSkin(a).native);
    auto b = ready(true);
    b.dirty = true;
    CHECK_FALSE(selectArmSkin(b).native);
    CHECK(std::string_view(selectArmSkin(b).reason) == "skin-publication-pending");
    CHECK(selectArmSkin(b).slim); // confirmed layout can still select the Alex fallback
    b.dirty = false;
    CHECK(selectArmSkin(b).native);
    a.dirty = true; // an old still-loaded A handle does not authorize the new A request
    CHECK_FALSE(selectArmSkin(a).native);
    a.loaded = false;
    a.dirty = false;
    CHECK_FALSE(selectArmSkin(a).native);
    a.loaded = true;
    CHECK(selectArmSkin(a).native);
}

TEST_CASE("Skin: modern base and sleeve layout admits square 64 and 128 only") {
    for (bool slim : {false, true}) {
        for (auto size : {64u, 128u}) {
            auto e = ready(slim); e.width = e.height = size;
            CHECK(selectArmSkin(e).native);
            CHECK(selectArmSkin(e).slim == slim);
        }
        for (auto size : {0u, 32u, 256u, 1024u}) {
            auto e = ready(slim); e.width = e.height = size;
            CHECK_FALSE(selectArmSkin(e).native);
        }
        auto legacy = ready(slim); legacy.height = 32;
        CHECK_FALSE(selectArmSkin(legacy).native); // no modern left/sleeve islands
        auto nonsquare = ready(slim); nonsquare.height = 128;
        CHECK_FALSE(selectArmSkin(nonsquare).native);
    }
}

TEST_CASE("Skin: selection has no stale reuse state across identity or readiness transitions") {
    auto a = ready();
    CHECK(selectArmSkin(a).native);
    auto pendingB = ready(true); pendingB.associated = false;
    auto selection = selectArmSkin(pendingB);
    CHECK_FALSE(selection.native); // never reuse A, including within the old 1-second window
    pendingB.associated = true; pendingB.loadingGeometry = true;
    CHECK_FALSE(selectArmSkin(pendingB).native);
    pendingB.loadingGeometry = false;
    CHECK(selectArmSkin(pendingB).native);
    CHECK(selectArmSkin(pendingB).slim);
    pendingB.loaded = false; // same identity; withdrawn GPU resources also fall back immediately
    CHECK_FALSE(selectArmSkin(pendingB).native);
    CHECK(selectArmSkin(a).native); // A -> B -> A
    CHECK_FALSE(selectArmSkin({}).native); // exit/reload/missing owner never authorize reuse
    CHECK_FALSE(selectArmSkin({}).slim); // unknown default is Steve, never previous Alex metadata
}
