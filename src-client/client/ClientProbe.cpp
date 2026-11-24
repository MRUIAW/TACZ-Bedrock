#include "client/ClientProbe.h"

#include <array>
#include <atomic>
#include <mutex>
#include <string>
#include <string_view>

#include "ll/api/event/EventBus.h"
#include "ll/api/event/ListenerBase.h"
#include "ll/api/event/command/ClientCommandRegisterEvent.h"
#include "ll/api/event/input/KeyInputEvent.h"
#include "ll/api/event/input/MouseInputEvent.h"
#include "ll/api/event/render/UIRenderEvent.h"
#include "mc/server/commands/CommandFlag.h"
#include "mc/server/commands/CommandRegistry.h"
#include "ll/api/network/packet/Packet.h"
#include "ll/api/service/TargetedBedrock.h"
#include "ll/api/thread/ClientThreadExecutor.h"

#include "mc/client/game/ClientInstance.h"
#include "mc/client/game/IMinecraftGame.h"
#include "mc/client/gui/CaretMeasureData.h"
#include "mc/client/gui/Font.h"
#include "mc/client/gui/FontHandle.h"
#include "mc/client/gui/FontRepository.h"
#include "mc/client/gui/TextAlignment.h"
#include "mc/client/gui/TextMeasureData.h"
#include "mc/client/gui/controls/VisualTree.h"
#include "mc/client/gui/screens/ScreenView.h"
#include "mc/client/player/LocalPlayer.h"
#include "mc/client/renderer/screen/MinecraftUIRenderContext.h"
#include "mc/deps/core/math/Color.h"
#include "mc/deps/input/HIDController.h"
#include "mc/deps/input/MouseAction.h"
#include "mc/deps/input/RectangleArea.h"
#include "mc/deps/nbt/CompoundTag.h"
#include "mc/deps/nbt/CompoundTagVariant.h"
#include "mc/world/item/ItemStack.h"

#include <fmt/format.h>

#include <windows.h>

#include "client/gameplay/ClientShooter.h"
#include "client/sound/GunSound.h"
#include "gun/Reload.h"
#include "gun/ShootRules.h"
#include "mod/TaczMod.h"
#include "nbt/AmmoItem.h"
#include "nbt/GunItem.h"
#include "net/DebugPackets.h"
#include "debug/RenderDebug.h"

namespace tacz::client::probe {
namespace {

std::mutex  replyMutex;
std::string lastReply = "no reply yet";
std::atomic<unsigned int> nextSeq{1};

// Server -> client reply. Handlers may run off the render thread.
class AckHandler final : public ll::network::PacketHandlerBase<AckHandler, net::DebugAckPacket> {
public:
    void handlePacket(NetworkIdentifier const&, NetEventCallback&, ll::network::PacketSide, net::DebugAckPacket const& packet) const {
        std::lock_guard lock(replyMutex);
        lastReply = packet.info;
    }
};

bool inGameplay() {
    if (!shooter::worldToken()) return false;
    auto client = ll::service::getClientInstance();
    return client && client->getLocalPlayer() && client->getScreenName().starts_with("hud_screen");
}

// Input callbacks come from the window procedure; touch game state on the client thread only.
void sendAction(std::string action) {
    ll::thread::ClientThreadExecutor::getDefault().execute([action = std::move(action)] {
        net::DebugActionPacket{nextSeq++, action}.sendToServer();
    });
}

bool hudView(ScreenView const& view) {
    auto const& tree = view.mVisualTree;
    return tree && std::string_view(*tree->mRootControlName).ends_with(".hud_screen");
}

void drawLine(MinecraftUIRenderContext& context, Font& font, float x, float y, std::string text) {
    TextMeasureData const  measure{1.0f, 0.0f, true, false, false, ui::TextAlignment::Left};
    CaretMeasureData const caret{-1, false};
    context.drawText(
        font,
        RectangleArea{x, x + 400, y, y + 10},
        std::move(text),
        mce::Color{1.f, 1.f, 0.4f, 1.f},
        1.0f,
        ui::TextAlignment::Left,
        measure,
        caret
    );
}

std::string signatureSummary(CommandRegistry const& registry, std::string const& name) {
    auto it = registry.mSignatures.find(name);
    if (it == registry.mSignatures.end()) return "missing";
    bool syncLocal = (it->second.flags.value & CommandFlagValue::SyncLocal) != CommandFlagValue::None;
    return fmt::format("overloads={}:syncLocal={}", it->second.overloads.size(), syncLocal ? 1 : 0);
}

std::array<ll::event::ListenerPtr, 3> listeners;

} // namespace

void enable() {
    auto& bus = ll::event::EventBus::getInstance();

    // Shooting, fire select (G) and reload (R) are handled by client/gameplay/ClientShooter.
    // Ctrl+P: packet-path ping to the server.
    listeners[0] = bus.emplaceListener<ll::event::input::KeyInputEvent>([](ll::event::input::KeyInputEvent& event) {
        if (!event.isDown() || event.controller().mTextboxIsFocused || !inGameplay()) return;
        if (event.keyCode() == 'P' && (GetKeyState(VK_CONTROL) & 0x8000)) sendAction("ping");
    });

    listeners[1] = bus.emplaceListener<ll::event::AfterUIRenderEvent>([](ll::event::AfterUIRenderEvent& event) {
        if (!debug::probeHud || !shooter::worldToken() || !hudView(event.screenView())) return;
        auto& context = event.uiRenderContext();
        auto fontOwner = context.mClient.getMinecraftGame_DEPRECATED().getFontRepository()
            ->getFontFromFontType("default").mDefaultFont.get();
        if (!fontOwner) return;
        auto& font = *fontOwner;
        std::string held = "-";
        if (auto client = ll::service::getClientInstance(); client && client->getLocalPlayer()) {
            auto& player = *client->getLocalPlayer();
            if (auto gun = nbt::readGun(player.getSelectedItem())) {
                int reserve = 0;
                auto const* entry = TaczMod::getInstance().gunPacks().gun(gun->gunId);
                if (entry && entry->data.ammoId) {
                    reserve = nbt::countAmmo(player, *entry->data.ammoId);
                }
                held = fmt::format(
                    "{} {} ammo={}{} reserve={} {}",
                    gun->gunId.toString(),
                    nbt::fireModeName(gun->fireMode),
                    gun->ammo,
                    entry && gun::hasChamberedRound(entry->data.bolt,gun->barrel) ? "+1" : "",
                    reserve,
                    gun::reloadStateName(shooter::reloadState())
                );
            }
        }
        std::string reply;
        {
            std::lock_guard lock(replyMutex);
            reply = lastReply;
        }
        drawLine(context, font, 4, 4, "[TACZ probe] held: " + held);
        drawLine(context, font, 4, 14, "[TACZ probe] server: " + reply);
        context.flushText(0, std::nullopt);
    });

    listeners[2] = bus.emplaceListener<ll::event::ClientCommandRegisterEvent>([](ll::event::ClientCommandRegisterEvent& event) {
        auto const& registry = event.commandRegistry();
        TaczMod::getInstance().getSelf().getLogger().info(
            "[cmd-audit] sigs={} rules={} tables={} cliversion={} time={} tacz={}",
            registry.mSignatures.size(),
            registry.mRules.size(),
            registry.mParseTables.size(),
            signatureSummary(registry, "cliversion"),
            signatureSummary(registry, "time"),
            signatureSummary(registry, "tacz")
        );
    });
}

void disable() {
    auto& bus = ll::event::EventBus::getInstance();
    for (auto& listener : listeners) {
        if (listener) bus.removeListener(listener);
        listener = nullptr;
    }
    sound::clear();
}

} // namespace tacz::client::probe
