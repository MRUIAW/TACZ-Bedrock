#include <doctest/doctest.h>
#include <ostream>

#include "model/BulletHole.h"
#include "model/TargetBlockRules.h"

using namespace tacz::model;

TEST_CASE("target identity accepts the native table and suppresses its bullet hole") {
    int table = 0;
    auto result = targetBlockIdentity(TargetVftableStatus::Ready, &table, &table);
    REQUIRE(result.has_value());
    CHECK(*result);
    CHECK_FALSE(hole::eligible(true, false, false, *result));
}

TEST_CASE("target identity mismatch is final and cannot consult the legacy name") {
    int target = 0, ordinary = 0;
    auto result = targetBlockIdentity(TargetVftableStatus::Ready, &ordinary, &target);
    REQUIRE(result.has_value());
    CHECK_FALSE(*result);
    CHECK(hole::eligible(true, false, false, *result));
    // Even a legacy-name positive cannot override a healthy native mismatch.
    CHECK_FALSE((result ? *result : true));
}

TEST_CASE("target startup failures always request fallback for matching and different pointers") {
    int target = 0, ordinary = 0;
    for (auto status : {TargetVftableStatus::Null, TargetVftableStatus::Unreadable,
                       TargetVftableStatus::AccessFault}) {
        for (void const* observed : {static_cast<void const*>(nullptr),
                                   static_cast<void const*>(&target), static_cast<void const*>(&ordinary)}) {
            auto result = targetBlockIdentity(status, observed, &target);
            CHECK_FALSE(result.has_value());
            for (bool legacy : {false, true}) {
                bool selected = result ? *result : legacy;
                CHECK(selected == legacy);
                CHECK(hole::eligible(true, false, false, selected) == !legacy);
            }
        }
    }
}

TEST_CASE("target null expected table cannot accidentally match null objects") {
    int table = 0;
    CHECK_FALSE(targetBlockIdentity(TargetVftableStatus::Ready, nullptr, nullptr).has_value());
    CHECK_FALSE(targetBlockIdentity(TargetVftableStatus::Ready, &table, nullptr).has_value());
    auto result = targetBlockIdentity(TargetVftableStatus::Ready, nullptr, &table);
    REQUIRE(result.has_value());
    CHECK_FALSE(*result);
}

TEST_CASE("target selection preserves cancellation explosion and non-block gates") {
    int target = 0, ordinary = 0;
    for (bool same : {false, true}) {
        auto result = targetBlockIdentity(TargetVftableStatus::Ready, same ? &target : &ordinary, &target);
        REQUIRE(result.has_value());
        for (bool block : {false, true}) for (bool explosive : {false, true}) for (bool cancelled : {false, true})
            CHECK(hole::eligible(block, explosive, cancelled, *result)
                == (block && !explosive && !cancelled && !same));
    }
}

TEST_CASE("target diagnostics distinguish startup failure causes") {
    CHECK(targetVftableStatusName(TargetVftableStatus::Ready) == "ready");
    CHECK(targetVftableStatusName(TargetVftableStatus::Null) == "null");
    CHECK(targetVftableStatusName(TargetVftableStatus::Unreadable) == "unreadable");
    CHECK(targetVftableStatusName(TargetVftableStatus::AccessFault) == "access-fault");
}
