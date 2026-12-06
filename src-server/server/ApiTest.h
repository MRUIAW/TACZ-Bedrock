#pragma once

// /tacz apitest (server) and /taczapi (client): call the public tacz::api surface and report the results
// in chat and in the log. The event monitor and event cancelling are off until a command turns them on.

#include <functional>
#include <string>
#include <string_view>
#include <vector>

#include <fmt/format.h>

#include "tacz/api/LogicalSide.h"
#include "tacz/api/entity/ShootResult.h"

namespace ll::command { class CommandHandle; }

namespace tacz::server::apitest {

using Sink = std::function<void(std::string const&)>;

// Logs every API event of that side (and sends it to `sink`, the chat of whoever enabled it).
void setMonitor(api::LogicalSide side, bool enabled, Sink sink = {});
// Cancels the named cancellable event of that side; "none" clears. False for an unknown name.
bool setCancel(api::LogicalSide side, std::string_view kind);
std::string_view cancelKinds();
void shutdown();

std::string_view shootResultName(api::entity::ShootResult result);

void registerServerCommand(ll::command::CommandHandle& command);

inline std::string stripColors(std::string_view text) {
    std::string out;
    out.reserve(text.size());
    for (size_t i = 0; i < text.size(); ++i) {
        if (text.compare(i, 2, "\xC2\xA7") == 0 && i + 2 < text.size()) { i += 2; continue; } // UTF-8 section sign
        out.push_back(text[i]);
    }
    return out;
}

struct Report {
    std::vector<std::string> lines;
    int                      pass = 0, fail = 0;

    void check(std::string_view name, bool ok, std::string const& detail = {}) {
        ++(ok ? pass : fail);
        lines.push_back(fmt::format("{} {}{}", ok ? "\xC2\xA7" "aPASS\xC2\xA7r" : "\xC2\xA7" "cFAIL\xC2\xA7r", name,
            detail.empty() ? std::string{} : " (" + detail + ")"));
    }
    void info(std::string const& text) { lines.push_back("\xC2\xA7" "7" + text + "\xC2\xA7r"); }
    [[nodiscard]] std::string summary(std::string_view what) const {
        return fmt::format("[apitest] {}: {} passed, {} failed", what, pass, fail);
    }
};

} // namespace tacz::server::apitest
