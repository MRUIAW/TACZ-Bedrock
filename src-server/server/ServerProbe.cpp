#include "server/ServerProbe.h"

#include <algorithm>
#include <memory>
#include <string>
#include <set>

#include "ll/api/command/CommandHandle.h"
#include "ll/api/command/CommandRegistrar.h"
#include "ll/api/event/EventBus.h"
#include "ll/api/event/ListenerBase.h"
#include "ll/api/event/command/ServerCommandRegisterEvent.h"
#include "ll/api/io/Logger.h"
#include "ll/api/network/packet/Packet.h"
#include "ll/api/service/Bedrock.h"

#include "mc/deps/nbt/CompoundTag.h"
#include "mc/network/ServerNetworkHandler.h"
#include "mc/server/ServerPlayer.h"
#include "mc/server/commands/CommandOrigin.h"
#include "mc/server/commands/CommandOutput.h"
#include "mc/server/commands/CommandPermissionLevel.h"
#include "mc/server/commands/CommandRawText.h"
#include "mc/server/commands/CommandSelector.h"
#include "mc/world/actor/player/Player.h"
#include "mc/world/item/ItemStack.h"

#include "debug/ScriptTaskDiagnostic.h"
#include "gun/ShootRules.h"
#include "mod/TaczMod.h"
#include "pack/GiveAmmoArguments.h"
#include "pack/GiveAttachmentArguments.h"
#include "nbt/AmmoItem.h"
#include "nbt/GunItem.h"
#include "nbt/PackItem.h"
#include "nbt/AttachmentItem.h"
#include "gun/AttachmentCommand.h"
#include "net/DebugPackets.h"
#include "server/InventoryWatch.h"
#include "nbt/InventorySync.h"

namespace tacz::server::probe {
namespace {

ll::io::Logger& logger() { return TaczMod::getInstance().getSelf().getLogger(); }

Player* originPlayer(CommandOrigin const& origin) {
    auto* entity = origin.getEntity();
    return entity && entity->isPlayer() ? static_cast<Player*>(entity) : nullptr;
}

} // namespace

// Command parameter structs need external linkage for LL's reflection (boost::pfr).
struct SetGunParams {
    std::string gunId;
};
struct GunListParams { std::string namespaceName; };

struct AmmoParams {
    int count;
};
struct GiveAmmoParams { CommandRawText ammoIdAndCount; };
struct GiveAttachmentParams { CommandRawText attachmentId; };
struct AttachParams { int slot; };
struct DetachParams { std::string type; };
struct AdminGunParams { CommandSelector<Actor> target; int value; };

namespace {

CommandRegistry const* registeredRegistry = nullptr;

void registerCommands(CommandRegistry const* target = nullptr) {
    auto registry = target ? target : ll::service::getCommandRegistry(false).operator->();
    if (!registry || registeredRegistry == registry) return;
    registeredRegistry = registry;
    auto& command = ll::command::CommandRegistrar::getServerInstance().getOrCreateCommand(
        "tacz",
        "TACZ items and diagnostics",
        CommandPermissionLevel::GameDirectors
    );
    command.overload<AttachParams>().text("attach").required("slot").execute(
        [](CommandOrigin const& origin,CommandOutput& output,AttachParams const& args) {
            auto* player=originPlayer(origin); if (!player) return output.error("Player only");
            auto error=nbt::attachInventoryItem(*player,args.slot);
            if (!error.empty()) { player->sendMessage("[TACZ] "+error); return output.error(error); }
            auto message="[TACZ] Attachment installed from inventory slot "+std::to_string(args.slot);
            player->sendMessage(message); output.success(message);
        });
    command.overload<DetachParams>().text("detach").required("type").execute(
        [](CommandOrigin const& origin,CommandOutput& output,DetachParams const& args) {
            auto* player=originPlayer(origin); if (!player) return output.error("Player only");
            auto type=gun::attachmentCommandType(args.type);
            auto error=type ? nbt::detachInventoryItem(*player,*type)
                : "Unknown attachment type; use SCOPE/MUZZLE/STOCK/GRIP/LASER/EXTENDED_MAG";
            if (!error.empty()) { player->sendMessage("[TACZ] "+error); return output.error(error); }
            auto message="[TACZ] Attachment detached: "+*type;
            player->sendMessage(message); output.success(message);
        });
    // /tacz packs : summary of loaded gun packs
    command.overload().text("packs").execute([](CommandOrigin const& origin, CommandOutput& output) {
        auto const& packs = TaczMod::getInstance().gunPacks();
        std::string msg   = "[TACZ] " + std::to_string(packs.packs().size()) + " pack(s), "
                        + std::to_string(packs.guns().size()) + " gun(s), " + std::to_string(packs.ammos().size())
                        + " ammo type(s)";
        if (auto* player = originPlayer(origin)) player->sendMessage(msg);
        output.success(msg);
        for (auto const& source:packs.packs()) {
            size_t count=0,missing=0;
            std::set<std::string> namespaces;
            for (auto const& [id,entry]:packs.guns()) if (entry.packName==source.name) {
                ++count; namespaces.insert(id.ns); missing+=packs.assetIssues().contains(id);
            }
            std::string ns;
            for (auto const& name:namespaces) ns+=(ns.empty() ? "" : ",")+name;
            auto line="[TACZ pack] "+source.name+" namespace="+(ns.empty() ? source.meta.ns : ns)
                +" guns="+std::to_string(count)+" missingAssets="+std::to_string(missing);
            logger().info("{}",line);
            if (auto* player=originPlayer(origin)) player->sendMessage(line);
            else output.success(line);
        }
    });
    auto listGuns=[](CommandOrigin const& origin,CommandOutput& output,std::string const& ns) {
        auto const& packs=TaczMod::getInstance().gunPacks();
        std::vector<std::string> chunks;
        std::string chunk;
        size_t count=0;
        for (auto const& [id,entry]:packs.guns()) if (ns.empty() || id.ns==ns) {
            auto name=id.toString();
            if (!chunk.empty() && chunk.size()+name.size()+2>180) { chunks.push_back(std::move(chunk)); chunk.clear(); }
            chunk+=(chunk.empty() ? "" : ", ")+name;
            ++count;
        }
        if (!chunk.empty()) chunks.push_back(std::move(chunk));
        auto send=[&](std::string const& line) {
            logger().info("{}",line);
            if (auto* player=originPlayer(origin)) player->sendMessage(line);
            output.success(line);
        };
        send("[TACZ guns] namespace="+(ns.empty() ? std::string("all") : ns)+" count="+std::to_string(count));
        for (size_t i=0;i<chunks.size();++i) send("["+std::to_string(i+1)+"/"+std::to_string(chunks.size())+"] "+chunks[i]);
    };
    command.overload().text("guns").execute([listGuns](CommandOrigin const& origin,CommandOutput& output) { listGuns(origin,output,{}); });
    command.overload<GunListParams>().text("guns").required("namespaceName")
        .execute([listGuns](CommandOrigin const& origin,CommandOutput& output,GunListParams const& params) { listGuns(origin,output,params.namespaceName); });
    // Java RootCommand requires OP level 2; share /tacz give's GameDirectors root.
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
    command.overload<GiveAttachmentParams>().text("give").text("attachment").required("attachmentId")
        .execute([](CommandOrigin const& origin,CommandOutput& output,GiveAttachmentParams const& params) {
            auto* player=originPlayer(origin); if (!player) return output.error("Player only");
            auto args=pack::parseGiveAttachmentArguments(params.attachmentId.mText);
            if (args.error!=pack::GiveAmmoError::None) return output.error("Usage: /tacz give attachment <attachmentId>");
            if (!args.id || !TaczMod::getInstance().gunPacks().attachment(*args.id))
                return output.error("Unknown attachment id: "+params.attachmentId.mText);
            if (!nbt::giveAttachment(*player,*args.id)) return output.error("Inventory full or tacz item BP unavailable");
            player->sendMessage("[TACZ] Gave 1 x "+args.id->toString());
            output.success("Gave attachment: "+args.id->toString());
        });
    auto giveAmmo=[](Player& player,pack::ResourceId const& id,int count,CommandOutput& output) {
        int left=std::clamp(count,1,64*36),given=0;
        given=nbt::giveAmmo(player,id,left); left-=given;
        player.sendMessage("[TACZ] Gave "+std::to_string(given)+" x "+id.toString()+(left ? " (item registration or overflow drop failed)" : ""));
        if (given == 0) return output.error("Inventory full or tacz item BP unavailable");
        output.success("Gave " + std::to_string(given) + " x " + id.toString());
    };
    command.overload<GiveAmmoParams>().text("give").text("ammo").required("ammoIdAndCount")
        .execute([giveAmmo](CommandOrigin const& origin,CommandOutput& output,GiveAmmoParams const& params) {
            auto* player=originPlayer(origin); if (!player) return output.error("Player only");
            auto args=pack::parseGiveAmmoArguments(params.ammoIdAndCount.mText);
            if (args.error==pack::GiveAmmoError::MissingId || args.error==pack::GiveAmmoError::InvalidQuotes
                || args.error==pack::GiveAmmoError::ExtraArguments)
                return output.error("Usage: /tacz give ammo <ammoId> [count]");
            if (!args.id || !TaczMod::getInstance().gunPacks().ammo(*args.id)) return output.error("Unknown ammo id");
            if (args.error==pack::GiveAmmoError::InvalidCount) return output.error("count: 1..2304");
            giveAmmo(*player,*args.id,args.count,output);
        });
    // /tacz ammo <count> : real TACZ ammo for the held gun, including legacy guns.
    command.overload<AmmoParams>()
        .text("ammo")
        .required("count")
        .execute([giveAmmo](CommandOrigin const& origin, CommandOutput& output, AmmoParams const& params) {
            auto* player = originPlayer(origin);
            if (!player) return output.error("Player only");
            auto gun   = nbt::readGun(player->getSelectedItem());
            auto entry = gun ? TaczMod::getInstance().gunPacks().gun(gun->gunId) : nullptr;
            if (!entry || !entry->data.ammoId) {
                player->sendMessage("[TACZ] Hold a gun first");
                return output.error("Hold a gun first");
            }
            if (params.count<1 || params.count>64*36) return output.error("count: 1..2304");
            giveAmmo(*player,*entry->data.ammoId,params.count,output);
        });
    auto giveGun=[](CommandOrigin const& origin, CommandOutput& output, SetGunParams const& params) {
            auto* player = originPlayer(origin);
            if (!player) return output.error("Player only");
            auto id  = pack::ResourceId::parse(params.gunId);
            auto gun = id ? TaczMod::getInstance().gunPacks().gun(*id) : nullptr;
            if (!gun) {
                player->sendMessage("[TACZ] Unknown gun id: " + params.gunId);
                return output.error("Unknown gun id");
            }
            if (!nbt::giveGun(*player,gun->id)) return output.error("Inventory full or tacz item BP unavailable");
            player->sendMessage("[TACZ] Gave "+gun->id.toString()+" (creative-tab initial NBT)");
            output.success("Gave gun: " + gun->id.toString());
    };
    command.overload<SetGunParams>().text("give").text("gun").required("gunId").execute(giveGun);
    // Compatibility command alias; old vanilla stacks with GunId still work.
    command.overload<SetGunParams>().text("setgun").required("gunId").execute(giveGun);
}

// Client -> server ping used by the probe HUD (R key). Replies with what the server sees.
class ActionHandler final : public ll::network::PacketHandlerBase<ActionHandler, net::DebugActionPacket> {
public:
    void handlePacket(NetworkIdentifier const& netId, NetEventCallback&, ll::network::PacketSide, net::DebugActionPacket const& packet) const {
        auto handler = ll::service::getServerNetworkHandler();
        if (!handler) return;
        auto* player = handler->_getServerPlayer(netId, packet.mSenderSubId);
        if (!player) return;

        auto        gun  = nbt::readGun(player->getSelectedItem());
        auto const* entry=gun ? TaczMod::getInstance().gunPacks().gun(gun->gunId) : nullptr;
        bool chambered=entry && gun::hasChamberedRound(entry->data.bolt,gun->barrel);
        std::string info = packet.action + " #" + std::to_string(packet.seq) + " from " + player->getRealName() + " gun="
                          + (gun ? gun->gunId.toString() + " " + nbt::fireModeName(gun->fireMode) + " ammo="
                                       + std::to_string(gun->ammo) + (chambered ? "+1" : "")
                                : std::string{"-"});
        logger().info("[probe] {}", info);
        net::DebugAckPacket{packet.seq, std::move(info)}.sendTo(*player);
    }
};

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
