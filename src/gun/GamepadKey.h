#pragma once

#include <array>
#include <cctype>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace tacz::gun::gamepad {

enum class Input : uint8_t {
    None      = 0,
    A         = 1,
    B         = 2,
    X         = 3,
    Y         = 4,
    DPadUp    = 5,
    DPadDown  = 6,
    DPadLeft  = 7,
    DPadRight = 8,
    LS        = 9,
    RS        = 10,
    LB        = 11,
    RB        = 12,
    Back      = 13,
    Start     = 14,
    LT        = 15,
    RT        = 16,
};

constexpr size_t InputCount = 17;

struct BedrockRaw {
    int  rawId     = -1;
    bool isTrigger = false;
    bool valid() const noexcept { return isTrigger ? (rawId == 0 || rawId == 1) : (rawId >= 0 && rawId <= 13); }
};

constexpr uint32_t bitOf(Input input) noexcept {
    auto const idx = static_cast<uint8_t>(input);
    return (idx > 0 && idx < InputCount) ? (1u << idx) : 0u;
}

constexpr bool isHeld(uint32_t heldMask, Input input) noexcept {
    return (heldMask & bitOf(input)) != 0u;
}

// Maps Bedrock GameController raw button index (0..13: 0=A, 1=B, 2=X, 3=Y, ...) to Input.
constexpr Input fromBedrockButton(int buttonIndex) noexcept {
    if (buttonIndex >= 0 && buttonIndex <= 13) {
        return static_cast<Input>(buttonIndex + 1);
    }
    return Input::None;
}

// Maps Bedrock Trigger index (0 = LT, 1 = RT) to Input.
constexpr Input fromBedrockTrigger(int triggerIndex) noexcept {
    if (triggerIndex == 0) return Input::LT;
    if (triggerIndex == 1) return Input::RT;
    return Input::None;
}

constexpr BedrockRaw toBedrockRaw(Input input) noexcept {
    auto const idx = static_cast<uint8_t>(input);
    if (idx >= 1 && idx <= 14) return {static_cast<int>(idx) - 1, false};
    if (input == Input::LT) return {0, true};
    if (input == Input::RT) return {1, true};
    return {-1, false};
}

constexpr std::string_view inputName(Input input) noexcept {
    switch (input) {
    case Input::A:         return "A";
    case Input::B:         return "B";
    case Input::X:         return "X";
    case Input::Y:         return "Y";
    case Input::DPadUp:    return "DPadUp";
    case Input::DPadDown:  return "DPadDown";
    case Input::DPadLeft:  return "DPadLeft";
    case Input::DPadRight: return "DPadRight";
    case Input::LS:        return "LS";
    case Input::RS:        return "RS";
    case Input::LB:        return "LB";
    case Input::RB:        return "RB";
    case Input::Back:      return "Back";
    case Input::Start:     return "Start";
    case Input::LT:        return "LT";
    case Input::RT:        return "RT";
    case Input::None:      break;
    }
    return {};
}

constexpr std::string_view inputShortLabel(Input input) noexcept {
    switch (input) {
    case Input::A:         return "A";
    case Input::B:         return "B";
    case Input::X:         return "X";
    case Input::Y:         return "Y";
    case Input::DPadUp:    return "Up";
    case Input::DPadDown:  return "Down";
    case Input::DPadLeft:  return "Left";
    case Input::DPadRight: return "Right";
    case Input::LS:        return "LS";
    case Input::RS:        return "RS";
    case Input::LB:        return "LB";
    case Input::RB:        return "RB";
    case Input::Back:      return "View";
    case Input::Start:     return "Menu";
    case Input::LT:        return "LT";
    case Input::RT:        return "RT";
    case Input::None:      break;
    }
    return {};
}

inline std::optional<Input> parseInput(std::string_view raw) {
    while (!raw.empty() && std::isspace(static_cast<unsigned char>(raw.front()))) raw.remove_prefix(1);
    while (!raw.empty() && std::isspace(static_cast<unsigned char>(raw.back()))) raw.remove_suffix(1);
    if (raw.empty()) return std::nullopt;
    std::string lower;
    lower.reserve(raw.size());
    for (char c : raw) {
        if (c == '_' || c == '-' || c == ' ') continue;
        lower.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
    }
    if (lower == "a" || lower == "facebuttondown") return Input::A;
    if (lower == "b" || lower == "facebuttonright") return Input::B;
    if (lower == "x" || lower == "facebuttonleft") return Input::X;
    if (lower == "y" || lower == "facebuttonup") return Input::Y;
    if (lower == "dpadup" || lower == "up") return Input::DPadUp;
    if (lower == "dpaddown" || lower == "down") return Input::DPadDown;
    if (lower == "dpadleft" || lower == "left") return Input::DPadLeft;
    if (lower == "dpadright" || lower == "right") return Input::DPadRight;
    if (lower == "ls" || lower == "l3" || lower == "leftstick") return Input::LS;
    if (lower == "rs" || lower == "r3" || lower == "rightstick") return Input::RS;
    if (lower == "lb" || lower == "l1" || lower == "leftbumper") return Input::LB;
    if (lower == "rb" || lower == "r1" || lower == "rightbumper") return Input::RB;
    if (lower == "back" || lower == "select" || lower == "view") return Input::Back;
    if (lower == "start" || lower == "menu" || lower == "options") return Input::Start;
    if (lower == "lt" || lower == "l2" || lower == "lefttrigger") return Input::LT;
    if (lower == "rt" || lower == "r2" || lower == "righttrigger") return Input::RT;
    return std::nullopt;
}

struct Binding {
    Input modifier = Input::None;
    Input key      = Input::None;

    constexpr bool valid() const noexcept { return key != Input::None && key != modifier; }
    constexpr bool hasModifier() const noexcept { return modifier != Input::None; }

    constexpr bool operator==(Binding const&) const noexcept = default;

    std::string text() const {
        if (!valid()) return "Disabled";
        if (modifier != Input::None) {
            return std::string(inputName(modifier)) + "+" + std::string(inputName(key));
        }
        return std::string(inputName(key));
    }

    // Matches when `pressed` just went down while `heldMask` (including `pressed` or prior state) has `modifier`.
    constexpr bool matchesPress(Input pressed, uint32_t heldMask) const noexcept {
        if (!valid() || pressed != key) return false;
        if (modifier != Input::None) {
            return isHeld(heldMask, modifier);
        }
        return true;
    }

    constexpr bool matchesAnyChord(Input pressed, uint32_t heldMask) const noexcept {
        if (!valid()) return false;
        if (modifier == Input::None) return pressed == key;
        return (pressed == key && isHeld(heldMask, modifier))
            || (pressed == modifier && isHeld(heldMask, key));
    }

    // Continuous hold check (used for shoot / aim / interact / hold-to-crawl).
    constexpr bool isActive(uint32_t heldMask) const noexcept {
        if (!valid()) return false;
        if (!isHeld(heldMask, key)) return false;
        if (modifier != Input::None && !isHeld(heldMask, modifier)) return false;
        return true;
    }
};

inline bool isDisabledToken(std::string_view raw) {
    while (!raw.empty() && std::isspace(static_cast<unsigned char>(raw.front()))) raw.remove_prefix(1);
    while (!raw.empty() && std::isspace(static_cast<unsigned char>(raw.back()))) raw.remove_suffix(1);
    if (raw.empty()) return true;
    if (raw.size() != 8) return false;
    std::string lower;
    lower.reserve(8);
    for (char c : raw) lower.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
    return lower == "disabled";
}

inline std::optional<Binding> parseBinding(std::string_view raw) {
    if (isDisabledToken(raw)) return std::nullopt;
    auto const plus = raw.find('+');
    if (plus == std::string_view::npos) {
        auto key = parseInput(raw);
        if (!key) return std::nullopt;
        return Binding{Input::None, *key};
    }
    if (raw.find('+', plus + 1) != std::string_view::npos) {
        return std::nullopt; // At most modifier + key
    }
    auto mod = parseInput(raw.substr(0, plus));
    auto key = parseInput(raw.substr(plus + 1));
    if (!mod || !key || *mod == *key) return std::nullopt;
    return Binding{*mod, *key};
}

inline std::string normalizeBinding(std::string_view raw, std::string_view fallback) {
    if (isDisabledToken(raw)) return "Disabled";
    if (auto parsed = parseBinding(raw)) return parsed->text();
    if (isDisabledToken(fallback)) return "Disabled";
    if (auto fb = parseBinding(fallback)) return fb->text();
    return "Disabled";
}

enum class Action : uint8_t {
    Shoot = 0,
    Aim,
    Unload,
    Crawl,
    Reload,
    Inspect,
    FireSelect,
    Melee,
    Zoom,
    Interact,
    Refit,
    OpenConfig,
    Count,
};

struct BindingSet {
    std::array<std::optional<Binding>, static_cast<size_t>(Action::Count)> bindings{};

    std::optional<Binding> const& get(Action a) const noexcept {
        return bindings[static_cast<size_t>(a)];
    }
    void set(Action a, std::optional<Binding> b) noexcept {
        bindings[static_cast<size_t>(a)] = b;
    }

    // Returns whether `pressed` matches `action`, suppressing plain single-button matches
    // whenever another action has a chord binding `<heldModifier>+<pressed>` that is currently satisfied.
    bool matchesPress(Action action, Input pressed, uint32_t heldMask, bool holdingGun) const noexcept {
        auto const& target = get(action);
        if (!target || !target->matchesPress(pressed, heldMask)) return false;
        if (!target->hasModifier()) {
            for (size_t i = 0; i < bindings.size(); ++i) {
                auto const other = static_cast<Action>(i);
                if (other == action) continue;
                if (!holdingGun && other != Action::OpenConfig && other != Action::Crawl) continue;
                auto const& ob = bindings[i];
                if (ob && ob->hasModifier() && ob->matchesPress(pressed, heldMask)) {
                    return false;
                }
            }
        }
        return true;
    }

    // Returns true if `pressed` is used as the primary key of any currently applicable TaCZ binding
    // so vanilla gameplay does not also trigger for that button press.
    bool shouldSwallowPress(Input pressed, uint32_t heldMask, bool holdingGun, bool crawlWithoutGun) const noexcept {
        for (size_t i = 0; i < bindings.size(); ++i) {
            auto const a = static_cast<Action>(i);
            auto const& b = bindings[i];
            if (!b || !b->matchesPress(pressed, heldMask)) continue;
            if (a == Action::OpenConfig) return true;
            if (a == Action::Crawl && (holdingGun || crawlWithoutGun)) return true;
            if (holdingGun) return true;
        }
        return false;
    }
};

// Tracks which gamepad inputs were swallowed on press so their matching release is also swallowed,
// while inputs pressed BEFORE holding a gun still deliver their release to vanilla (preventing stuck actions).
class SwallowTracker {
public:
    bool onPress(Input input, bool shouldSwallow) noexcept {
        uint32_t const bit = bitOf(input);
        if (!bit) return false;
        if (shouldSwallow) {
            mSwallowedMask |= bit;
            return true;
        }
        mSwallowedMask &= ~bit;
        return false;
    }

    bool onRelease(Input input) noexcept {
        uint32_t const bit = bitOf(input);
        if (!bit) return false;
        bool const was = (mSwallowedMask & bit) != 0u;
        mSwallowedMask &= ~bit;
        return was;
    }

    void reset() noexcept { mSwallowedMask = 0; }
    uint32_t mask() const noexcept { return mSwallowedMask; }

private:
    uint32_t mSwallowedMask = 0;
};

} // namespace tacz::gun::gamepad
