#include <doctest/doctest.h>
#include <ostream>

#include "model/SkinThreadReport.h"

using namespace tacz::model;

TEST_CASE("Skin threads: uninitialized markers never authorize owner access") {
    struct Case { bool present, initialized, same; std::string_view state; };
    for (auto const& c : {
        Case{false, false, false, "owner-missing"},
        Case{false, true, true, "owner-missing"},
        Case{true, false, false, "owner-uninitialized"},
        Case{true, false, true, "owner-uninitialized"},
        Case{true, true, false, "different-thread"},
        Case{true, true, true, "same-as-command-thread"}}) {
        SkinThreadMarkers m;
        m.present = c.present; m.initialized = c.initialized; m.sameCommand = c.same;
        CHECK(skinThreadState(m) == c.state);
    }
}

TEST_CASE("Skin threads: render evidence requires an observed initialized owner") {
    struct Case { bool present, initialized, observed, same; std::string_view state; };
    for (auto const& c : {
        Case{false, true, true, true, "owner-missing"},
        Case{true, false, true, true, "owner-uninitialized"},
        Case{true, true, false, true, "render-unobserved"},
        Case{true, true, true, false, "different-from-render-thread"},
        Case{true, true, true, true, "same-as-render-thread"}}) {
        SkinThreadMarkers m;
        m.present = c.present; m.initialized = c.initialized;
        m.renderObserved = c.observed; m.sameRender = c.same;
        CHECK(skinThreadRenderState(m) == c.state);
    }
}

TEST_CASE("Skin threads: owner identity requires both pointer and control block") {
    struct Case { bool present, control, pointer; std::string_view state; };
    for (auto const& c : {
        Case{false, true, true, "owner-comparison-unavailable"},
        Case{true, true, true, "same-owner-object-as-path1"},
        Case{true, true, false, "same-control-block-different-pointer"},
        Case{true, false, true, "same-pointer-different-control-block"},
        Case{true, false, false, "different-owner-object"}})
        CHECK(skinThreadOwnerRelation(c.present, c.control, c.pointer) == c.state);
}

TEST_CASE("Skin threads: scalar report preserves markers without hash based equality") {
    SkinThreadMarkers m{true, 3, true, 42, 7, false, true, false};
    CHECK(formatSkinThreadMarkers(m) == "implPresent=1 useCount=3 initialized=1 ownerThreadHash=42 threadCheckIndex=7 sameCommand=0 state=different-thread renderObserved=1 sameRender=0 renderState=different-from-render-thread");
    m.initialized = false; m.sameCommand = true; m.ownerHash = 0;
    CHECK(skinThreadState(m) == "owner-uninitialized");
    CHECK(formatSkinThreadMarkers({}).find("state=owner-missing") != std::string::npos);
}
