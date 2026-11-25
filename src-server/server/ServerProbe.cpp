#include "server/ServerProbe.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <string>

#include <fmt/format.h>

#include "ll/api/command/CommandHandle.h"
#include "ll/api/command/CommandRegistrar.h"
#include "ll/api/event/EventBus.h"
#include "ll/api/event/ListenerBase.h"
#include "ll/api/event/command/ServerCommandRegisterEvent.h"
#include "ll/api/io/Logger.h"
#include "ll/api/service/Bedrock.h"

#include "mc/server/commands/CommandOrigin.h"
#include "mc/server/commands/CommandOutput.h"
#include "mc/server/commands/CommandPermissionLevel.h"
#include "mc/server/commands/CommandRawText.h"
#include "mc/server/commands/CommandSelector.h"
#include "mc/world/actor/player/Player.h"
#include "mc/world/level/Level.h"

#include "mod/TaczMod.h"
#include "nbt/AmmoItem.h"
#include "nbt/GunItem.h"
#include "nbt/PackItem.h"
#include "net/ReloadGunPacksPacket.h"
#include "server/Workbench.h"
#include "pack/GiveAmmoArguments.h"
#include "pack/GiveAttachmentArguments.h"
#include "server/CreativeCatalog.h"
#include "server/InventoryWatch.h"
#include "server/Shooter.h"
#ifdef TACZ_CLIENT
#include "client/ClientReload.h"
#endif

namespace tacz::server::probe {
namespace {

ll::io::Logger& logger() { return TaczMod::getInstance().getSelf().getLogger(); }

Player* originPlayer(CommandOrigin const& origin) {
    auto* entity = origin.getEntity();
    return entity && entity->isPlayer() ? static_cast<Player*>(entity) : nullptr;
}

std::atomic<uint64_t> reloadSequence{0};

} // namespace

// Command parameter structs need external linkage for LL's reflection (boost::pfr).
struct GiveGunParams {
    std::string gunId;
};
struct GiveAmmoParams { CommandRawText ammoIdAndCount; };
struct GiveAttachmentParams { CommandRawText attachmentId; };
struct AdminGunParams { CommandSelector<Actor> target; int value; };
struct AttachmentLockParams { CommandSelector<Actor> target; bool locked; };

namespace {

CommandRegistry const* registeredRegistry = nullptr;

void registerCommands(CommandRegistry const* target = nullptr) {
    auto registry = target ? target : ll::service::getCommandRegistry(false).operator->();
    if (!registry || registeredRegistry == registry) return;
    registeredRegistry = registry;
    auto& command = ll::command::CommandRegistrar::getServerInstance().getOrCreateCommand(
        "tacz",
        "TACZ commands",
        CommandPermissionLevel::GameDirectors
    );

    // --- Java official /tacz subcommands (OP level 2 / GameDirectors) ---
    for (auto field:{nbt::admin::Field::DummyAmmo,nbt::admin::Field::HideFlags}) {
        bool dummy=field==nbt::admin::Field::DummyAmmo;
        command.overload<AdminGunParams>().text(dummy ? "dummy" : "hide_tooltip_part")
            .required("target").required("value")
            .execute([field](CommandOrigin const& origin,CommandOutput& output,AdminGunParams const& params) {
                if (!nbt::admin::makeEdit(field,params.value))
                    return output.error("value: integer 0..2147483647");
                int modified=0;
                for (auto* target:params.target.results(origin))
                    if (target && nbt::editMainHandGun(*target,field,params.value)) ++modified;
                auto message="[TACZ] Modified "+std::to_string(modified)+" living target(s)' main-hand gun(s)";
                if (modified==0) message+="; no living target holding a gun matched";
                if (auto* player=originPlayer(origin)) player->sendMessage(message);
                if (modified==0) output.error(message);
                else output.success(message);
                output.mSuccessCount=modified; // Java returns the affected entity count.
            });
    }

    command.overload<AttachmentLockParams>().text("attachment_lock")
        .required("target").required("locked")
        .execute([](CommandOrigin const& origin, CommandOutput& output, AttachmentLockParams const& params) {
            int modified = 0;
            for (auto* target : params.target.results(origin))
                if (target && nbt::setMainHandAttachmentLock(*target, params.locked)) ++modified;
            auto message = "[TACZ] Set attachment_lock=" + std::string(params.locked ? "true" : "false")
                + " on " + std::to_string(modified) + " living target(s)' main-hand gun(s)";
            if (modified == 0) message += "; no living target holding a gun matched";
            if (auto* player = originPlayer(origin)) player->sendMessage(message);
            if (modified == 0) output.error(message);
            else output.success(message);
            output.mSuccessCount = modified; // Java returns the affected entity count.
        });

    command.overload().text("reload")
        .execute([](CommandOrigin const& origin, CommandOutput& output) {
            auto const start = std::chrono::steady_clock::now();
            TaczMod::getInstance().reloadGunPacks();
            workbench::reloadConfig();
            if (auto level = ll::service::getLevel()) {
                creative::onGunPacksReloadedServer(*level);
            }
            nbt::onPackReload();
            shooter::onPackReload();
            auto const seq = reloadSequence.fetch_add(1, std::memory_order_relaxed) + 1;
#ifdef TACZ_CLIENT
            client::reload::markLocalSequence(seq);
            client::reload::onPackReload();
#endif
            if (auto level = ll::service::getLevel()) {
                level->forEachPlayer([seq](Player& target) {
                    net::ReloadGunPacksPacket{seq}.sendTo(target);
                    return true;
                });
            }
            auto const elapsedUs = std::chrono::duration_cast<std::chrono::microseconds>(
                std::chrono::steady_clock::now() - start
            ).count();
            auto packs = TaczMod::getInstance().gunPacksSnapshot();
            auto message = fmt::format(
                "[TACZ] Reloaded gun packs in {:.2f} ms ({} packs, {} guns, {} ammo, {} attachments)",
                static_cast<double>(elapsedUs) / 1000.0,
                packs->packs().size(),
                packs->guns().size(),
                packs->ammos().size(),
                packs->attachments().size()
            );
            logger().info("{}", message);
            if (auto* player = originPlayer(origin)) player->sendMessage(message);
            output.success(message);
            output.mSuccessCount = 1;
        });

    // --- Temporary Bedrock item-grant subcommands (kept until Creative Inventory & Gun Smith Table land) ---
    command.overload<GiveGunParams>().text("give").text("gun").required("gunId")
        .execute([](CommandOrigin const& origin, CommandOutput& output, GiveGunParams const& params) {
            auto* player = originPlayer(origin);
            if (!player) return output.error("Player only");
            auto id  = pack::ResourceId::parse(params.gunId);
            auto gun = id ? TaczMod::getInstance().gunPacks().gun(*id) : nullptr;
            if (!gun) {
                player->sendMessage("[TACZ] Unknown gun id: " + params.gunId);
                return output.error("Unknown gun id");
            }
            if (!nbt::giveGun(*player, gun->id)) return output.error("Inventory full or tacz item BP unavailable");
            player->sendMessage("[TACZ] Gave " + gun->id.toString() + " (creative-tab initial NBT)");
            output.success("Gave gun: " + gun->id.toString());
        });

    command.overload<GiveAmmoParams>().text("give").text("ammo").required("ammoIdAndCount")
        .execute([](CommandOrigin const& origin, CommandOutput& output, GiveAmmoParams const& params) {
            auto* player = originPlayer(origin);
            if (!player) return output.error("Player only");
            auto args = pack::parseGiveAmmoArguments(params.ammoIdAndCount.mText);
            if (args.error == pack::GiveAmmoError::MissingId || args.error == pack::GiveAmmoError::InvalidQuotes
                || args.error == pack::GiveAmmoError::ExtraArguments)
                return output.error("Usage: /tacz give ammo <ammoId> [count]");
            if (!args.id || !TaczMod::getInstance().gunPacks().ammo(*args.id)) return output.error("Unknown ammo id");
            if (args.error == pack::GiveAmmoError::InvalidCount) return output.error("count: 1..2304");
            int left = std::clamp(args.count, 1, 64 * 36);
            int given = nbt::giveAmmo(*player, *args.id, left);
            left -= given;
            player->sendMessage("[TACZ] Gave " + std::to_string(given) + " x " + args.id->toString()
                + (left ? " (item registration or overflow drop failed)" : ""));
            if (given == 0) return output.error("Inventory full or tacz item BP unavailable");
            output.success("Gave " + std::to_string(given) + " x " + args.id->toString());
        });

    command.overload<GiveAttachmentParams>().text("give").text("attachment").required("attachmentId")
        .execute([](CommandOrigin const& origin, CommandOutput& output, GiveAttachmentParams const& params) {
            auto* player = originPlayer(origin);
            if (!player) return output.error("Player only");
            auto args = pack::parseGiveAttachmentArguments(params.attachmentId.mText);
            if (args.error != pack::GiveAmmoError::None) return output.error("Usage: /tacz give attachment <attachmentId>");
            if (!args.id || !TaczMod::getInstance().gunPacks().attachment(*args.id))
                return output.error("Unknown attachment id: " + params.attachmentId.mText);
            if (!nbt::giveAttachment(*player, *args.id)) return output.error("Inventory full or tacz item BP unavailable");
            player->sendMessage("[TACZ] Gave 1 x " + args.id->toString());
            output.success("Gave attachment: " + args.id->toString());
        });
}

ll::event::ListenerPtr commandListener;

} // namespace

void subscribeCommands() {
    if (commandListener) return;
    // Register during ServerCommandRegisterEvent per LeviLamina standard; guard against duplicate registration
    // for the same CommandRegistry pointer while still handling fresh registries on single-player world loads.
    commandListener = ll::event::EventBus::getInstance().emplaceListener<ll::event::ServerCommandRegisterEvent>(
        [](ll::event::ServerCommandRegisterEvent& event) { registerCommands(&event.commandRegistry()); }
    );
}

void load() { subscribeCommands(); }

void enable() {
    subscribeCommands();
    // On BDS or hot-reload the registry may already exist without having fired ServerCommandRegisterEvent to this listener.
    if (auto registry = ll::service::getCommandRegistry(false)) registerCommands(&*registry);
}

void disable() {
    invwatch::disable();
    if (commandListener) ll::event::EventBus::getInstance().removeListener(commandListener);
    commandListener = nullptr;
    registeredRegistry = nullptr;
}

} // namespace tacz::server::probe
