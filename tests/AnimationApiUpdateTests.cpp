#include <chrono>
#include <thread>

#include <doctest/doctest.h>

#include "tacz/api/client/animation/AnimationController.h"

TEST_CASE("Public animation update visits all track numbers in ascending order when unbound") {
    using namespace tacz::api::client::animation;

    auto controller = Animations::createControllerFromJson(R"({"animations":{
        "low":{"bones":{"root":{"position":{"0":[16,0,0],"2":[16,0,0]}}}},
        "high":{"bones":{"root":{"position":{"0":[32,0,0],"2":[32,0,0]}}}}
    }})");
    REQUIRE(controller);
    int const firstLine = controller->addTrackLine();
    int const secondLine = controller->addTrackLine();
    int const low = controller->assignNewTrack(secondLine);
    int const high = controller->assignNewTrack(firstLine);
    constexpr int outside = 7;
    REQUIRE(low == 0);
    REQUIRE(high == 1);
    controller->runAnimation("low", low, false, PlayType::PLAY_ONCE_HOLD);
    controller->runAnimation("high", high, false, PlayType::PLAY_ONCE_HOLD);
    controller->runAnimation("low", outside, true, PlayType::PLAY_ONCE_HOLD);
    auto const before = controller->getTrackStatus(outside);
    REQUIRE(before.exists);

    DiscreteTrackArray bound;
    auto const firstBoundLine = bound.addTrackLine();
    auto const secondBoundLine = bound.addTrackLine();
    REQUIRE(bound.assignNewTrack(secondBoundLine) == low);
    REQUIRE(bound.assignNewTrack(firstBoundLine) == high);
    controller->setUpdatingTrackArray(&bound);
    auto const boundPose = controller->update();
    REQUIRE(boundPose.size() == 1);
    REQUIRE(boundPose.front().pose.translation.has_value());
    CHECK((*boundPose.front().pose.translation)[0] == doctest::Approx(1.f)); // high, then low overwrites
    CHECK(controller->getTrackStatus(outside).progress == before.progress);

    controller->setUpdatingTrackArray(nullptr);
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
    auto const unboundPose = controller->update();
    CHECK(controller->getTrackStatus(outside).progress > before.progress);
    REQUIRE(unboundPose.size() == 1);
    REQUIRE(unboundPose.front().pose.translation.has_value());
    CHECK((*unboundPose.front().pose.translation)[0] == doctest::Approx(3.f)); // low, high overwrites, outside adds
}
