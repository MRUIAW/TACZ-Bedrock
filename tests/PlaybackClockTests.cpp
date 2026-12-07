#include <doctest/doctest.h>

#include "model/Aiming.h"
#include "model/ReplayClock.h"
#include "model/ViewTurnInertia.h"

using tacz::model::ReplayClock;

TEST_CASE("Playback tick alpha shares one monotonic coordinate with animation time") {
    ReplayClock clock;
    ReplayClock::Input input{.tick = 42, .tickAlpha = .2f};
    auto const start = clock.advance(input, 0);
    CHECK(start.sampleTick == doctest::Approx(42.2));
    CHECK(start.dtSeconds == 0);

    input.tickAlpha = .5f;
    auto const ahead = clock.advance(input, .016);
    CHECK(ahead.sampleTick == doctest::Approx(42.5));
    CHECK(ahead.dtSeconds == doctest::Approx(.015));

    input.tickAlpha = .49f;
    auto const held = clock.advance(input, .016);
    CHECK(held.sampleTick == ahead.sampleTick);
    CHECK(held.replayTimeSeconds == held.sampleTick * ReplayClock::SecondsPerTick);
    CHECK(held.alpha == ahead.alpha);
    CHECK(held.dtSeconds == 0);

    input.tick = 43;
    input.tickAlpha = .1f;
    auto const next = clock.advance(input, .016);
    CHECK(next.sampleTick == doctest::Approx(43.1));
    CHECK(next.replayTimeSeconds == next.sampleTick * ReplayClock::SecondsPerTick);
    CHECK(next.dtSeconds == doctest::Approx(next.replayTimeSeconds - held.replayTimeSeconds));
}

TEST_CASE("Playback fallback carries phase through uneven tick intervals at different speeds") {
    for (double const speed : {.5, 1., 2.}) {
        CAPTURE(speed);
        ReplayClock clock;
        ReplayClock::Input input{.tick = 10, .speed = speed};
        auto last = clock.advance(input, 0);
        for (int const interval : {45, 55, 45, 55}) {
            // A 45/55 ms interval on the timeline takes interval/speed in wall time.
            for (int elapsed = 5; elapsed < interval; elapsed += 5) {
                auto const frame = clock.advance(input, .005 / speed);
                CHECK(frame.sampleTick > last.sampleTick);
                CHECK(frame.sampleTick < static_cast<double>(input.tick + 1));
                CHECK(frame.alpha >= 0.f);
                CHECK(frame.alpha < 1.f);
                last = frame;
            }
            ++input.tick;
            auto const frame = clock.advance(input, .005 / speed);
            CHECK(frame.sampleTick == doctest::Approx(std::max(static_cast<double>(input.tick), last.sampleTick + .1)));
            CHECK(frame.alpha < 1.f);
            if (interval == 55) CHECK(frame.alpha > 0.f);
            last = frame;
        }
    }
}

TEST_CASE("Playback fallback scales wall time by replay speed") {
    for (double const speed : {.5, 1., 2.}) {
        ReplayClock clock;
        ReplayClock::Input input{.tick = 10, .speed = speed};
        clock.advance(input, 0);
        auto const frame = clock.advance(input, .01);
        CHECK(frame.alpha == doctest::Approx(.2 * speed));
        CHECK(frame.dtSeconds == doctest::Approx(.01 * speed));
    }
}

TEST_CASE("Playback fallback stays inside the simulation tick when the next tick is late") {
    ReplayClock clock;
    ReplayClock::Input input{.tick = 1'000'000'000};
    auto previous = clock.advance(input, 0);
    for (int frame = 0; frame < 60; ++frame) {
        auto const next = clock.advance(input, .016);
        CHECK(next.sampleTick >= previous.sampleTick);
        CHECK(next.sampleTick < static_cast<double>(input.tick + 1));
        CHECK(next.alpha < 1.f);
        previous = next;
    }
}

TEST_CASE("Playback clock freezes paused preview and advances paused export samples") {
    for (bool const hasTickAlpha : {false, true}) {
        CAPTURE(hasTickAlpha);
        ReplayClock clock;
        ReplayClock::Input input{.tick = 12, .paused = true};
        auto const paused = clock.advance(input, 0);
        input.nativeAlpha = .5f;
        if (hasTickAlpha) input.tickAlpha = .5f;
        auto const frozen = clock.advance(input, .2);
        CHECK(frozen.sampleTick == paused.sampleTick);
        CHECK(frozen.dtSeconds == 0);

        input.exporting = true;
        auto const exported = clock.advance(input, 0);
        CHECK(exported.sampleTick == 12.5);
        CHECK(exported.dtSeconds == doctest::Approx(.025));
        input.tick = 13;
        input.nativeAlpha = .25f;
        if (hasTickAlpha) input.tickAlpha = .25f;
        auto const next = clock.advance(input, 0);
        CHECK(next.sampleTick == 13.25);
        CHECK(next.dtSeconds == doctest::Approx(.0375));

        input.exporting = false;
        input.tick = 4;
        ++input.seekGeneration;
        auto const seek = clock.advance(input, .1);
        CHECK(seek.sampleTick == (hasTickAlpha ? 4.25 : 4.));
        CHECK(seek.dtSeconds == 0);
    }
}

TEST_CASE("Replay ADS reset starts from the seek target and pause preserves the filter") {
    tacz::model::AimDynamics view;
    view.update(1.f, .05);
    view.resetTo(.65f);
    CHECK(view.update(.65f, 0) == .65f);
    CHECK(view.update(.65f, .06) == .65f);

    auto const moving = view.update(.9f, .016);
    CHECK(view.update(.9f, 0) == moving);
    CHECK(view.update(.9f, 0) == moving);
    CHECK(view.update(.9f, .016) > moving);

    view.resetTo(.25f);
    CHECK(view.update(.25f, 0) == .25f);
    CHECK(view.update(.25f, .1) == .25f);
}

TEST_CASE("Playback settles a paused seek at the first tick after catch-up") {
    ReplayClock clock;
    ReplayClock::Input input{.tick = 20};
    clock.advance(input, 0);
    input.seekGeneration = 1;
    input.tick = 12;
    input.paused = true;
    input.catchingUp = true;
    CHECK(clock.advance(input, .016).sampleTick == 12);
    input.tick = 15;
    input.tickAlpha = .25f;
    input.catchingUp = false;
    auto const settled = clock.advance(input, .016);
    CHECK(settled.sampleTick == 15.25);
    CHECK(settled.dtSeconds == 0);
}

TEST_CASE("Playback state sample tick aligns with post-next_tick record delivery") {
    using tacz::model::resolveStateTickOffset;
    using tacz::model::stateSampleTickFor;

    int64_t offset = 1;
    // Tick 0 baseline never clears the offset; state sample stays clamped at 0.
    offset = resolveStateTickOffset(offset, 0, int64_t{0}, true);
    CHECK(offset == 1);
    CHECK(stateSampleTickFor(0.25, offset) == doctest::Approx(0.0));

    // Playback delivers tick T records then increments currentTick to T + 1.
    offset = resolveStateTickOffset(offset, 61, int64_t{60}, false);
    CHECK(offset == 1);
    CHECK(stateSampleTickFor(61.25, offset) == doctest::Approx(60.25));

    // A baseline record at frameTick must not prematurely switch offset to 0.
    offset = resolveStateTickOffset(offset, 61, int64_t{61}, true);
    CHECK(offset == 1);

    // If a runtime delivers non-baseline records at frameTick itself, adapt to 0.
    offset = resolveStateTickOffset(offset, 61, int64_t{61}, false);
    CHECK(offset == 0);
    CHECK(stateSampleTickFor(61.25, offset) == doctest::Approx(61.25));
}

TEST_CASE("Replay ViewTurnBob sways during turn, stays continuous across ticks, and springs back") {
    tacz::model::ViewTurnBob bob;
    bob.tick(0.0, 0.0); // tick 0: initialized at rest

    // Tick 1: view turns +20 deg in yaw, then stops turning for subsequent ticks.
    bob.tick(0.0, 20.0);
    auto const startTick1 = bob.frame(0.0, 0.0, 0.0f);
    auto const midTick1   = bob.frame(0.0, 10.0, 0.5f);
    auto const endTick1   = bob.frame(0.0, 20.0, 1.0f);
    CHECK(startTick1.dy == doctest::Approx(0.0));
    CHECK(midTick1.dy == doctest::Approx(5.0));
    CHECK(endTick1.dy == doctest::Approx(10.0));

    // Tick 2: view holds at 20 deg; start of tick 2 matches end of tick 1 and decays smoothly.
    bob.tick(0.0, 20.0);
    auto const startTick2 = bob.frame(0.0, 20.0, 0.0f);
    auto const endTick2   = bob.frame(0.0, 20.0, 1.0f);
    CHECK(startTick2.dy == doctest::Approx(endTick1.dy));
    CHECK(endTick2.dy == doctest::Approx(5.0));

    // After holding still for several ticks, the gun must spring back to center (~0).
    for (int i = 0; i < 12; ++i) {
        bob.tick(0.0, 20.0);
    }
    auto const settled = bob.frame(0.0, 20.0, 1.0f);
    CHECK(std::abs(settled.dy) < 0.01);
    CHECK(std::abs(settled.sy) < 0.01f);
}
