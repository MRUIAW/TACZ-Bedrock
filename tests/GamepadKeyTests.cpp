#include <doctest/doctest.h>

#include "gun/GamepadKey.h"
#include "model/SettingsLayout.h"
#include "model/TaczConfig.h"

using namespace tacz::gun::gamepad;

TEST_CASE("GamepadKey: parses and formats single buttons, triggers, combos, and Disabled") {
    auto rt = parseBinding("RT");
    REQUIRE(rt.has_value());
    CHECK(rt->modifier == Input::None);
    CHECK(rt->key == Input::RT);
    CHECK(rt->text() == "RT");
    CHECK(toBedrockRaw(Input::RT).isTrigger);
    CHECK(toBedrockRaw(Input::RT).rawId == 1);

    auto lt = parseBinding("l2");
    REQUIRE(lt.has_value());
    CHECK(lt->key == Input::LT);
    CHECK(lt->text() == "LT");
    CHECK(toBedrockRaw(Input::LT).isTrigger);
    CHECK(toBedrockRaw(Input::LT).rawId == 0);

    CHECK_FALSE(toBedrockRaw(Input::A).isTrigger);
    CHECK(toBedrockRaw(Input::A).rawId == 0);
    CHECK(toBedrockRaw(Input::B).rawId == 1);
    CHECK(toBedrockRaw(Input::X).rawId == 2);
    CHECK(toBedrockRaw(Input::Y).rawId == 3);
    CHECK(fromBedrockButton(0) == Input::A);
    CHECK(fromBedrockButton(2) == Input::X);
    CHECK(fromBedrockButton(3) == Input::Y);
    CHECK(fromBedrockButton(13) == Input::Start);
    CHECK(fromBedrockButton(-1) == Input::None);
    CHECK(fromBedrockButton(14) == Input::None);

    auto combo = parseBinding("lb+x");
    REQUIRE(combo.has_value());
    CHECK(combo->modifier == Input::LB);
    CHECK(combo->key == Input::X);
    CHECK(combo->text() == "LB+X");

    auto dpad = parseBinding("dpad_down");
    REQUIRE(dpad.has_value());
    CHECK(dpad->key == Input::DPadDown);
    CHECK(dpad->text() == "DPadDown");

    CHECK_FALSE(parseBinding("Disabled").has_value());
    CHECK_FALSE(parseBinding("").has_value());
    CHECK_FALSE(parseBinding("X+X").has_value());
    CHECK_FALSE(parseBinding("LB+RB+X").has_value());
    CHECK_FALSE(parseBinding("Bogus").has_value());

    CHECK(normalizeBinding("  disabled ", "RT") == "Disabled");
    CHECK(normalizeBinding("bad_value", "LB+X") == "LB+X");
    CHECK(normalizeBinding("r1+dpad_left", "X") == "RB+DPadLeft");
}

TEST_CASE("GamepadKey: chord precedence suppresses plain key when modifier is held") {
    BindingSet set;
    set.set(Action::Reload, parseBinding("X"));
    set.set(Action::Unload, parseBinding("LB+X"));
    set.set(Action::OpenConfig, parseBinding("LB+DPadDown"));
    set.set(Action::Crawl, parseBinding("DPadDown"));

    uint32_t const onlyX = bitOf(Input::X);
    CHECK(set.matchesPress(Action::Reload, Input::X, onlyX, true));
    CHECK_FALSE(set.matchesPress(Action::Unload, Input::X, onlyX, true));

    uint32_t const lbAndX = bitOf(Input::LB) | bitOf(Input::X);
    CHECK_FALSE(set.matchesPress(Action::Reload, Input::X, lbAndX, true));
    CHECK(set.matchesPress(Action::Unload, Input::X, lbAndX, true));

    // Global chord OpenConfig overrides Crawl when LB is held even without a gun.
    uint32_t const lbAndDown = bitOf(Input::LB) | bitOf(Input::DPadDown);
    CHECK(set.matchesPress(Action::OpenConfig, Input::DPadDown, lbAndDown, false));
    CHECK_FALSE(set.matchesPress(Action::Crawl, Input::DPadDown, lbAndDown, false));
    CHECK(set.shouldSwallowPress(Input::DPadDown, lbAndDown, false, false));
    CHECK_FALSE(set.shouldSwallowPress(Input::DPadDown, bitOf(Input::DPadDown), false, false));
    CHECK(set.shouldSwallowPress(Input::DPadDown, bitOf(Input::DPadDown), false, true));
}

TEST_CASE("GamepadKey: SwallowTracker pairs swallowed presses with their matching release") {
    SwallowTracker tracker;
    CHECK(tracker.onPress(Input::RT, true));
    CHECK(tracker.onRelease(Input::RT));
    CHECK_FALSE(tracker.onRelease(Input::RT));

    // Press made while not holding a gun is NOT swallowed, so its release passes to vanilla too.
    CHECK_FALSE(tracker.onPress(Input::RT, false));
    CHECK_FALSE(tracker.onRelease(Input::RT));
}

TEST_CASE("ClientConfig serializes and normalizes all 12 gamepad keybindings") {
    tacz::model::config::ClientConfig cfg;
    cfg.gamepadShootKey      = "rb";
    cfg.gamepadAimKey        = "lb";
    cfg.gamepadReloadKey     = "Disabled";
    cfg.gamepadUnloadKey     = "lt+x";
    cfg.gamepadOpenConfigKey = "back+start";
    auto const json = tacz::model::config::toJson(cfg);
    auto const back = tacz::model::config::clientConfigFromJson(json);

    CHECK(back.gamepadShootKey == "RB");
    CHECK(back.gamepadAimKey == "LB");
    CHECK(back.gamepadReloadKey == "Disabled");
    CHECK(back.gamepadUnloadKey == "LT+X");
    CHECK(back.gamepadOpenConfigKey == "Back+Start");
    CHECK(back.gamepadFireSelectKey == "DPadLeft");
    CHECK(back.gamepadRefitKey == "DPadRight");
}

TEST_CASE("SettingsTableLayout: dual-column hotkeys geometry stays non-overlapping across sizes") {
    using namespace tacz::model::settings_ui;
    for (float w : {460.f, 640.f, 960.f}) {
        auto const t = SettingsTableLayout::fit(w, 380.f, 12, 0, 12);
        REQUIRE(t.usable());
        CHECK(t.hotkeyKeyboardX() > t.nameX + 80.f);
        CHECK(t.hotkeyKeyboardX() + t.hotkeyKeyboardWidth() < t.gamepadKeyX());
        CHECK(t.gamepadKeyX() + t.gamepadKeyWidth() <= t.tableLeft + t.contentWidth() + 0.01f);
        CHECK(t.headActionX(true) + SettingsTableLayout::headActionWidth < t.hotkeyKeyboardX());
        CHECK(t.hotkeyColumn(t.nameX + 5.f) == SettingsTableLayout::Column::Name);
        CHECK(t.hotkeyColumn(t.hotkeyKeyboardX() + 5.f) == SettingsTableLayout::Column::Key);
        CHECK(t.hotkeyColumn(t.gamepadKeyX() + 5.f) == SettingsTableLayout::Column::Gamepad);
    }
}
