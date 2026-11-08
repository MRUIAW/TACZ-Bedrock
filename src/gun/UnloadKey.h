#pragma once
#include <optional>
#include <string>
#include <string_view>

namespace tacz::gun::unload {
enum Modifier : unsigned { Alt = 1, Ctrl = 2, Shift = 4 };
struct KeyBinding {
    int key = 'R';
    unsigned modifiers = Alt;
    bool matches(int code, unsigned held) const { return code == key && held == modifiers; }
    std::string text() const {
        std::string out;
        if (modifiers & Ctrl) out += "Ctrl+";
        if (modifiers & Alt) out += "Alt+";
        if (modifiers & Shift) out += "Shift+";
        if (key >= 0x70 && key <= 0x7b) out += "F" + std::to_string(key - 0x70 + 1);
        else if (key == 0x20) out += "Space";
        else out += char(key);
        return out;
    }
};
inline std::optional<KeyBinding> parseKey(std::string_view text) {
    KeyBinding result{0, 0};
    for (auto plus = text.find('+'); plus != std::string_view::npos; plus = text.find('+')) {
        auto part = text.substr(0, plus);
        unsigned bit = part == "Alt" ? Alt : part == "Ctrl" ? Ctrl : part == "Shift" ? Shift : 0;
        if (!bit || (result.modifiers & bit)) return {};
        result.modifiers |= bit;
        text.remove_prefix(plus + 1);
    }
    if (text.size() == 1 && ((text[0] >= 'A' && text[0] <= 'Z') || (text[0] >= '0' && text[0] <= '9'))) result.key = text[0];
    else if (text == "Space") result.key = 0x20;
    else for (int n = 1; n <= 12; ++n) if (text == "F" + std::to_string(n)) result.key = 0x70 + n - 1;
    if (!result.key) return {};
    return result;
}
inline bool ordinaryReload(int key, unsigned modifiers, KeyBinding const& unload) {
    return key == 'R' && !(modifiers & Alt) && !unload.matches(key, modifiers);
}
}
