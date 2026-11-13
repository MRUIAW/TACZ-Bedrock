#include "client/gameplay/ClientInputHandoff.h"

#include <atomic>
#include "ll/api/command/CommandHandle.h"
#include "ll/api/command/CommandRegistrar.h"
#include "ll/api/event/EventBus.h"
#include "ll/api/event/command/ClientCommandRegisterEvent.h"
#include "mc/deps/input/Mouse.h"
#include "mc/deps/input/MouseAction.h"
#include "mc/deps/input/MouseDevice.h"

namespace tacz::client::inputhandoff {
struct ToggleParams { int value; };
namespace {
std::recursive_mutex inputMutex;
std::atomic<bool> handoffEnabled{true};
thread_local bool syntheticRelease = false;
ll::event::ListenerPtr commandListener;

void registerCommands() {
    auto& command = ll::command::CommandRegistrar::getClientInstance().getOrCreateCommand(
        "taczinput", "TACZ mouse hold handoff (client)");
    command.overload<ToggleParams>().text("handoff").required("value")
        .execute([](CommandOrigin const&, CommandOutput& output, ToggleParams const& params) {
            if (params.value < 0 || params.value > 1) return output.error("handoff: 0 or 1 (default 1)");
            std::lock_guard lock(inputMutex);
            handoffEnabled = params.value != 0;
            output.success("TACZ input handoff=" + std::to_string(params.value));
        });
}
}

std::recursive_mutex& mutex() { return inputMutex; }
bool synthetic() { return syntheticRelease; }
bool enabled() { return handoffEnabled.load(); }
void releaseVanilla(char button) {
    std::lock_guard lock(inputMutex);
    if (syntheticRelease) return;
    struct ReleaseScope {
        ReleaseScope() { syntheticRelease = true; }
        ~ReleaseScope() { syntheticRelease = false; }
    } scope;
    // Mouse.h:14 and MouseDevice.h:15-16,29-30 (LL 26.60 SDK).
    auto& mouse = Mouse::_instance();
    mouse.feed(button, MouseAction::DataUp, mouse._x, mouse._y, 0, 0, true);
}
void enable() {
    handoffEnabled = true;
    commandListener = ll::event::EventBus::getInstance().emplaceListener<ll::event::ClientCommandRegisterEvent>(
        [](auto&) { registerCommands(); });
}
void disable() {
    if (commandListener) ll::event::EventBus::getInstance().removeListener(commandListener);
    commandListener = nullptr;
}
} // namespace tacz::client::inputhandoff
