#include "server/Workbench.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

#include "ll/api/event/EventBus.h"
#include "ll/api/event/ListenerBase.h"
#include "ll/api/event/player/PlayerDestroyBlockEvent.h"
#include "ll/api/event/player/PlayerDisconnectEvent.h"
#include "ll/api/event/player/PlayerInteractBlockEvent.h"
#include "ll/api/event/player/PlayerPlaceBlockEvent.h"
#include "ll/api/io/Logger.h"
#include "ll/api/network/packet/Packet.h"
#include "ll/api/service/Bedrock.h"

#include "mc/deps/core/string/HashedString.h"
#include "mc/deps/nbt/ByteTag.h"
#include "mc/deps/nbt/CompoundTag.h"
#include "mc/deps/nbt/CompoundTagVariant.h"
#include "mc/deps/nbt/DoubleTag.h"
#include "mc/deps/nbt/FloatTag.h"
#include "mc/deps/nbt/Int64Tag.h"
#include "mc/deps/nbt/IntTag.h"
#include "mc/deps/nbt/ListTag.h"
#include "mc/deps/nbt/StringTag.h"
#include "mc/legacy/ActorUniqueID.h"
#include "mc/network/ServerNetworkHandler.h"
#include "mc/server/ServerPlayer.h"
#include "mc/world/actor/player/Inventory.h"
#include "mc/world/actor/player/Player.h"
#include "mc/world/item/Item.h"
#include "mc/world/item/ItemStack.h"
#include "mc/world/item/ItemTag.h"
#include "mc/world/item/SaveContext.h"
#include "mc/world/level/BlockPos.h"
#include "mc/world/level/BlockSource.h"
#include "mc/world/level/block/Block.h"
#include "mc/world/level/block/BlockChangeContext.h"
#include "mc/world/level/material/Material.h"

#include "debug/InventoryWatch.h"
#include "gun/WorkbenchCraft.h"
#include "mod/TaczMod.h"
#include "nbt/AmmoItem.h"
#include "nbt/GunItem.h"
#include "nbt/GunNbt.h"
#include "nbt/InventorySync.h"
#include "nbt/PackItem.h"
#include "net/WorkbenchPackets.h"

namespace tacz::server::workbench {
namespace {

using Clock = std::chrono::steady_clock;
namespace wb = tacz::gun::workbench;

constexpr auto OpenDebounce = std::chrono::milliseconds(150);

struct TableBlockState {
    std::string cardinal = "north";
    int         part     = 0;
};

struct Session {
    pack::ResourceId  blockId{"tacz", "gun_smith_table"};
    BlockPos          rootPos{};
    int               dimension         = 0;
    uint64_t          openSequence      = 0;
    uint64_t          lastCraftSequence = 0;
    Clock::time_point lastOpenAt{};
};

std::mutex                              mutex;
std::unordered_map<int64_t, Session>    sessions;
uint64_t                                nextOpenSequence = 0;
std::array<ll::event::ListenerPtr, 5>   listeners;

ll::io::Logger& logger() { return TaczMod::getInstance().getSelf().getLogger(); }

bool isServerSidePlayer(Player& player) {
    if (player.isClientSide() || !ll::service::getLevel()) return false;
    return ServerPlayer::tryGetFromEntity(player.getEntityContext(), false) != nullptr;
}

Player* senderOf(NetworkIdentifier const& netId, SubClientId subId) {
    auto handler = ll::service::getServerNetworkHandler();
    return handler ? handler->_getServerPlayer(netId, subId) : nullptr;
}

TableBlockState readTableState(Block const& block) {
    TableBlockState out;
    auto const& ser = block.mSerializationId.get();
    if (!ser.contains("states", Tag::Compound)) return out;
    auto const& states = ser["states"].get<CompoundTag>();
    if (states.contains("minecraft:cardinal_direction", Tag::String)) {
        out.cardinal = static_cast<std::string const&>(states["minecraft:cardinal_direction"]);
    }
    if (states.contains("tacz:part", Tag::Int)) {
        out.part = static_cast<int>(states["tacz:part"]);
    } else if (states.contains("tacz:part", Tag::Byte)) {
        out.part = static_cast<int>(states["tacz:part"]);
    }
    return out;
}

optional_ref<Block const> makeTablePartnerBlock(Block const& footBlock, TableBlockState const& state, int targetPart) {
    if (auto clone = footBlock.mSerializationId.get().clone()) {
        if (clone->contains("states", Tag::Compound)) {
            (*clone)["states"].get<CompoundTag>()["tacz:part"] = IntTag{targetPart};
            if (auto resolved = Block::tryGetFromRegistry(*clone)) return resolved;
        }
    }
    Block::BlockStatesType states;
    states.emplace_back("minecraft:cardinal_direction", state.cardinal);
    states.emplace_back("tacz:part", targetPart);
    return Block::tryGetFromRegistry(HashedString{"tacz:gun_smith_table"}, states);
}

bool isReplaceableForPartner(BlockSource const& region, BlockPos const& pos, Block const& block) {
    if (block.isAir() || block.getMaterial().mLiquid) return true;
    return block.getBlockType().canBeBuiltOver(block, region, pos);
}

bool isWithinHeightAndLoaded(BlockSource const& region, BlockPos const& pos) {
    if (pos.y < region.getMinHeight() || pos.y >= region.getMaxHeight()) return false;
    return region.hasChunksAt(pos, 0, false);
}

BlockPos partnerOf(BlockPos const& pos, TableBlockState const& state) {
    auto off = wb::footToHeadOffset(state.cardinal);
    if (state.part == 0) return BlockPos{pos.x + off.dx, pos.y, pos.z + off.dz};
    return BlockPos{pos.x - off.dx, pos.y, pos.z - off.dz};
}

double distanceSqToTable(Vec3 const& playerPos, BlockPos const& pos) {
    double const dx = static_cast<double>(playerPos.x) - (static_cast<double>(pos.x) + 0.5);
    double const dy = static_cast<double>(playerPos.y) - (static_cast<double>(pos.y) + 0.5);
    double const dz = static_cast<double>(playerPos.z) - (static_cast<double>(pos.z) + 0.5);
    return dx * dx + dy * dy + dz * dz;
}

bool playerNearTable(Player const& player, BlockSource const& region, BlockPos const& rootPos) {
    if (!isWithinHeightAndLoaded(region, rootPos)) return false;
    auto const& rootBlock = region.getBlock(rootPos);
    if (!wb::isGunSmithTableBlockName(rootBlock.getTypeName())) return false;
    auto const state     = readTableState(rootBlock);
    auto const partner   = partnerOf(rootPos, state);
    double const maxDistSq = wb::MaxInteractDistance * wb::MaxInteractDistance;
    auto const& pPos     = player.getPosition();
    return distanceSqToTable(pPos, rootPos) <= maxDistSq || distanceSqToTable(pPos, partner) <= maxDistSq;
}

std::unique_ptr<Tag> jsonToTag(nlohmann::json const& value) {
    if (value.is_boolean()) return std::make_unique<ByteTag>(value.get<bool>() ? 1 : 0);
    if (value.is_number_integer()) {
        int64_t const v = value.get<int64_t>();
        if (v >= std::numeric_limits<int32_t>::min() && v <= std::numeric_limits<int32_t>::max()) {
            return std::make_unique<IntTag>(static_cast<int32_t>(v));
        }
        return std::make_unique<Int64Tag>(v);
    }
    if (value.is_number_float()) return std::make_unique<FloatTag>(value.get<float>());
    if (value.is_string()) return std::make_unique<StringTag>(value.get<std::string>());
    if (value.is_object()) {
        auto compound = std::make_unique<CompoundTag>();
        for (auto const& [k, v] : value.items()) {
            if (auto child = jsonToTag(v)) {
                compound->put(k, std::move(child));
            }
        }
        return compound;
    }
    if (value.is_array()) {
        auto list = std::make_unique<ListTag>();
        for (auto const& elem : value) {
            if (auto child = jsonToTag(elem)) list->add(std::move(child));
        }
        return list;
    }
    return nullptr;
}

void mergeJsonNbt(CompoundTag& dst, nlohmann::json const& obj) {
    if (!obj.is_object()) return;
    for (auto const& [k, v] : obj.items()) {
        if (auto tag = jsonToTag(v)) {
            dst.put(k, std::move(tag));
        }
    }
}

void giveStackWithSync(Player& player, ItemStack& stack, char const* reason) {
    if (stack.isNull()) return;
    auto& inventory = player.getInventory();
    int const size  = inventory.getContainerSize();
    struct BeforeSlot {
        bool        wasNull = true;
        int         count   = 0;
        std::string typeName;
    };
    std::vector<BeforeSlot> before(static_cast<size_t>(size));
    for (int slot = 0; slot < size; ++slot) {
        auto const& cur = inventory.getItem(slot);
        before[static_cast<size_t>(slot)] = {cur.isNull(), cur.isNull() ? 0 : static_cast<int>(cur.mCount), cur.isNull() ? std::string{} : cur.getTypeName()};
    }
    {
        debug::invwatch::ModWriteScope modWrite{reason, -1, &inventory};
        inventory.add(stack);
    }
    for (int slot = 0; slot < size; ++slot) {
        auto const& cur = inventory.getItem(slot);
        auto const& old = before[static_cast<size_t>(slot)];
        bool const changed = (old.wasNull != cur.isNull())
                          || (!cur.isNull() && (static_cast<int>(cur.mCount) != old.count || cur.getTypeName() != old.typeName));
        if (changed) nbt::sendTrackedInventorySlot(player, slot, old.count, reason);
    }
    if (!stack.isNull()) {
        player.drop(stack, false);
    }
}

bool deliverCraftedOutput(Player& player, pack::GunPackRegistry const& packs, pack::RecipeResult const& res) {
    switch (res.kind) {
    case pack::RecipeResultKind::Gun: {
        auto const* gun = packs.gun(res.id);
        if (!gun) return false;
        for (int i = 0; i < res.count; ++i) {
            ItemStack stack;
            stack.reinit(std::string(pack::itemType(pack::ItemKind::Gun)), 1, 0);
            if (stack.isNull()) return false;
            auto tag                    = std::make_unique<CompoundTag>();
            (*tag)[nbt::GunId]          = StringTag{res.id.toString()};
            auto mode                   = gun->data.fireModes.empty() ? std::nullopt : gun->data.fireModes.front();
            (*tag)[nbt::GunFireMode]    = StringTag{nbt::fireModeName(mode)};
            (*tag)[nbt::GunCurrentAmmoCount] = IntTag{std::max(0, res.ammoCount)};
            (*tag)[nbt::HasBulletInBarrel]   = ByteTag{0};
            if (gun->data.heat) (*tag)["HeatAmount"] = FloatTag{0.0f};
            for (auto const& [slotConst, attId] : res.attachments) {
                if (!packs.attachment(attId)) continue;
                ItemStack attStack;
                attStack.reinit(std::string(pack::itemType(pack::ItemKind::Attachment)), 1, 0);
                if (attStack.isNull()) continue;
                nbt::writeAttachmentId(attStack, attId);
                if (auto saved = attStack.save(SaveContext{})) {
                    (*saved)["id"]    = StringTag{std::string(pack::itemType(pack::ItemKind::Attachment))};
                    (*saved)["Count"] = ByteTag{1};
                    (*tag)["Attachment" + slotConst] = *saved;
                }
            }
            if (res.nbt) mergeJsonNbt(*tag, *res.nbt);
            stack.setUserData(std::move(tag));
            giveStackWithSync(player, stack, "workbench-craft/gun");
        }
        return true;
    }
    case pack::RecipeResultKind::Ammo: {
        auto const* ammo = packs.ammo(res.id);
        if (!ammo) return false;
        if (!res.nbt) {
            return nbt::giveAmmo(player, res.id, res.count) > 0;
        }
        int const limit = pack::ammoStackLimit(ammo->index.stackSize);
        for (int chunk : pack::splitAmmo(res.count, limit)) {
            ItemStack stack;
            stack.reinit(std::string(pack::itemType(pack::ItemKind::Ammo)), chunk, 0);
            if (stack.isNull()) return false;
            auto tag           = std::make_unique<CompoundTag>();
            (*tag)[nbt::AmmoId] = StringTag{res.id.toString()};
            mergeJsonNbt(*tag, *res.nbt);
            stack.setUserData(std::move(tag));
            giveStackWithSync(player, stack, "workbench-craft/ammo");
        }
        return true;
    }
    case pack::RecipeResultKind::Attachment: {
        if (!packs.attachment(res.id)) return false;
        for (int i = 0; i < res.count; ++i) {
            ItemStack stack;
            stack.reinit(std::string(pack::itemType(pack::ItemKind::Attachment)), 1, 0);
            if (stack.isNull()) return false;
            auto tag               = std::make_unique<CompoundTag>();
            (*tag)["AttachmentId"] = StringTag{res.id.toString()};
            if (res.nbt) mergeJsonNbt(*tag, *res.nbt);
            stack.setUserData(std::move(tag));
            giveStackWithSync(player, stack, "workbench-craft/attachment");
        }
        return true;
    }
    case pack::RecipeResultKind::Custom: {
        std::string const bedrockId = wb::mapJavaItemToBedrock(res.id.toString());
        ItemStack probe;
        probe.reinit(bedrockId, 1, 0);
        if (probe.isNull()) {
            probe.reinit(res.id.toString(), 1, 0);
            if (probe.isNull()) return false;
        }
        std::string const resolvedId = probe.getTypeName();
        int const         maxStack   = std::max(1, static_cast<int>(probe.getMaxStackSize()));
        int               remaining  = std::max(1, res.count);
        while (remaining > 0) {
            int const chunk = std::min(remaining, maxStack);
            ItemStack stack;
            stack.reinit(resolvedId, chunk, 0);
            if (stack.isNull()) return false;
            if (res.nbt) {
                auto tag = stack.mUserData ? stack.mUserData->clone() : std::make_unique<CompoundTag>();
                mergeJsonNbt(*tag, *res.nbt);
                stack.setUserData(std::move(tag));
            }
            giveStackWithSync(player, stack, "workbench-craft/custom");
            remaining -= chunk;
        }
        return true;
    }
    }
    return false;
}

void handleCraftRequest(Player& player, wb::wire::CraftRequestMsg const& req) {
    auto reply = [&](bool ok, std::string msg) {
        net::WorkbenchCraftResultPacket{wb::wire::CraftResultMsg{req.sequence, ok, std::move(msg)}}.sendTo(player);
    };

    if (!player.isAlive() || player.isDead() || player.isSpectator()) {
        reply(false, "cannot_craft");
        return;
    }

    int64_t const uid = player.getOrCreateUniqueID().rawID;
    Session       session;
    {
        std::lock_guard lock(mutex);
        auto it = sessions.find(uid);
        if (it == sessions.end()) {
            reply(false, "no_session");
            return;
        }
        if (req.sequence == 0 || req.sequence <= it->second.lastCraftSequence) {
            return; // replayed or out-of-order
        }
        it->second.lastCraftSequence = req.sequence;
        session                      = it->second;
    }

    if (static_cast<int>(player.getDimensionId()) != session.dimension
        || !playerNearTable(player, player.getDimensionBlockSource(), session.rootPos)) {
        reply(false, "too_far");
        return;
    }

    auto recipeId = pack::ResourceId::parse(req.recipeId);
    if (!recipeId) {
        reply(false, "invalid_recipe");
        return;
    }

    auto packs = TaczMod::getInstance().gunPacksSnapshot();
    auto const* recipe = packs->recipe(*recipeId);
    if (!recipe || !wb::isRecipeAllowedOnTable(*packs, session.blockId, *recipe, false)) {
        reply(false, "unavailable_recipe");
        return;
    }

    if (!player.isCreative()) {
        auto& inventory = player.getInventory();
        int const invSize = std::min(inventory.getContainerSize(), 36);
        std::vector<wb::InventorySlotSummary> slots;
        slots.reserve(static_cast<size_t>(invSize));
        for (int slot = 0; slot < invSize; ++slot) {
            auto const& stack = inventory.getItem(slot);
            slots.push_back({slot, stack.isNull() ? 0 : static_cast<int>(stack.mCount)});
        }

        auto matches = [&](size_t matIdx, size_t slotIdx) -> bool {
            auto const& stack = inventory.getItem(slots[slotIdx].slot);
            if (stack.isNull()) return false;
            return wb::matchesMaterial(
                recipe->materials[matIdx],
                stack.getTypeName(),
                [&](std::string const& tag) {
                    Item const* itemPtr = stack.mItem.get();
                    if (!itemPtr) return false;
                    ItemTag itemTag{HashedString{tag}};
                    return itemPtr->hasTag(itemTag);
                }
            );
        };
        auto need = [&](size_t matIdx) -> int { return recipe->materials[matIdx].count; };

        auto plan = wb::planMaterialDeduction(slots, recipe->materials.size(), matches, need);
        if (!plan.ok) {
            reply(false, "insufficient_materials");
            return;
        }

        // Phase 2: authoritative slot deduction with ModWriteScope + tracked slot sync.
        for (auto const& step : plan.steps) {
            auto const& cur = inventory.getItem(step.slot);
            int const before = cur.isNull() ? 0 : static_cast<int>(cur.mCount);
            ItemStack next(cur);
            next.remove(step.removeCount);
            {
                debug::invwatch::ModWriteScope modWrite{"workbench-craft/deduct", step.slot, &inventory};
                inventory.setItemWithForceBalance(step.slot, next, true);
            }
            nbt::sendTrackedInventorySlot(player, step.slot, before, "workbench-craft/deduct");
        }
    }

    if (!deliverCraftedOutput(player, *packs, recipe->result)) {
        logger().warn("[workbench] failed to build output for recipe={} player={}", recipe->id.toString(), player.getRealName());
        reply(false, "output_failed");
        return;
    }

    logger().info("[workbench] {} crafted {} x{}", player.getRealName(), recipe->id.toString(), recipe->result.count);
    reply(true, {});
}

class WorkbenchCraftRequestHandler final
: public ll::network::PacketHandlerBase<WorkbenchCraftRequestHandler, net::WorkbenchCraftRequestPacket> {
public:
    void handlePacket(
        NetworkIdentifier const&               id,
        NetEventCallback&,
        ll::network::PacketSide,
        net::WorkbenchCraftRequestPacket const& packet
    ) const {
        if (!packet.request) return;
        auto* player = senderOf(id, packet.mSenderSubId);
        if (!player) return;
        handleCraftRequest(*player, *packet.request);
    }
};

} // namespace

void enable() {
    auto& bus = ll::event::EventBus::getInstance();

    listeners[0] = bus.emplaceListener<ll::event::PlayerPlacingBlockEvent>([](ll::event::PlayerPlacingBlockEvent& event) {
        auto& player = event.self();
        if (!isServerSidePlayer(player)) return;
        auto const& held = player.getSelectedItem();
        if (held.isNull() || !wb::isGunSmithTableBlockName(held.getTypeName())) return;
        auto& region = player.getDimensionBlockSource();
        if (!isWithinHeightAndLoaded(region, event.pos())) {
            event.cancel();
            return;
        }
        auto const& clicked         = region.getBlock(event.pos());
        bool const  replacesClicked = clicked.getBlockType().canBeBuiltOver(clicked, region, event.pos());
        auto const  foot            = wb::workbenchFootPos(
            event.pos().x,
            event.pos().y,
            event.pos().z,
            event.face(),
            replacesClicked
        );
        BlockPos const footPos{foot.x, foot.y, foot.z};
        auto const     dir = wb::cardinalFromYaw(player.getRotation().y);
        auto const     off = wb::footToHeadOffset(dir);
        BlockPos const partner{footPos.x + off.dx, footPos.y, footPos.z + off.dz};
        if (!isWithinHeightAndLoaded(region, footPos) || !isReplaceableForPartner(region, footPos, region.getBlock(footPos))
            || !isWithinHeightAndLoaded(region, partner) || !isReplaceableForPartner(region, partner, region.getBlock(partner))) {
            event.cancel();
        }
    });

    listeners[1] = bus.emplaceListener<ll::event::PlayerPlacedBlockEvent>([](ll::event::PlayerPlacedBlockEvent& event) {
        auto& player = event.self();
        if (!isServerSidePlayer(player)) return;
        auto const& placed = event.placedBlock();
        if (!wb::isGunSmithTableBlockName(placed.getTypeName())) return;
        auto const state = readTableState(placed);
        if (state.part != 0) return;
        auto& region     = player.getDimensionBlockSource();
        BlockPos const partner = partnerOf(event.pos(), state);
        if (!isWithinHeightAndLoaded(region, partner) || !isReplaceableForPartner(region, partner, region.getBlock(partner))) {
            return;
        }
        if (auto headBlock = makeTablePartnerBlock(placed, state, 1)) {
            region.setBlock(partner, *headBlock, 3, nullptr, BlockChangeContext{});
        } else {
            logger().warn("[workbench] could not resolve partner block permutation dir={}", state.cardinal);
        }
    });

    listeners[2] = bus.emplaceListener<ll::event::PlayerDestroyBlockEvent>([](ll::event::PlayerDestroyBlockEvent& event) {
        auto& player = event.self();
        if (!isServerSidePlayer(player)) return;
        auto& region = player.getDimensionBlockSource();
        auto const& block = region.getBlock(event.pos());
        if (!wb::isGunSmithTableBlockName(block.getTypeName())) return;
        auto const state       = readTableState(block);
        BlockPos const partner = partnerOf(event.pos(), state);
        if (!isWithinHeightAndLoaded(region, partner)) return;
        auto const& partnerBlock = region.getBlock(partner);
        if (!wb::isGunSmithTableBlockName(partnerBlock.getTypeName())) return;
        auto const partnerState = readTableState(partnerBlock);
        if (partnerState.part != state.part && partnerState.cardinal == state.cardinal) {
            if (auto air = Block::tryGetFromRegistry(HashedString{"minecraft:air"})) {
                // Removing partner via setBlock(air) suppresses a duplicate second drop in survival.
                region.setBlock(partner, *air, 3, nullptr, BlockChangeContext{});
            }
        }
    });

    listeners[3] = bus.emplaceListener<ll::event::PlayerInteractBlockEvent>([](ll::event::PlayerInteractBlockEvent& event) {
        auto& player = event.self();
        if (!isServerSidePlayer(player)) return;
        if (player.isSneaking() || !player.isAlive() || player.isDead() || player.isSpectator()) return;
        auto& region = player.getDimensionBlockSource();
        Block const& block = event.block() ? *event.block() : region.getBlock(event.blockPos());
        if (!wb::isGunSmithTableBlockName(block.getTypeName())) return;

        event.cancel();
        auto const state   = readTableState(block);
        BlockPos const rootPos = (state.part == 1) ? partnerOf(event.blockPos(), state) : event.blockPos();

        int64_t const uid = player.getOrCreateUniqueID().rawID;
        auto const    now = Clock::now();
        uint64_t      seq = 0;
        {
            std::lock_guard lock(mutex);
            auto& sess = sessions[uid];
            if (sess.openSequence != 0 && sess.rootPos == rootPos && now - sess.lastOpenAt < OpenDebounce) {
                return;
            }
            seq             = ++nextOpenSequence;
            sess.blockId    = pack::ResourceId{"tacz", "gun_smith_table"};
            sess.rootPos    = rootPos;
            sess.dimension  = static_cast<int>(player.getDimensionId());
            sess.openSequence = seq;
            sess.lastOpenAt = now;
        }
        net::WorkbenchOpenPacket{wb::wire::OpenMsg{"tacz:gun_smith_table", rootPos.x, rootPos.y, rootPos.z, seq}}.sendTo(player);
    });

    listeners[4] = bus.emplaceListener<ll::event::PlayerDisconnectEvent>([](ll::event::PlayerDisconnectEvent& event) {
        std::lock_guard lock(mutex);
        sessions.erase(event.self().getOrCreateUniqueID().rawID);
    });
}

void disable() {
    auto& bus = ll::event::EventBus::getInstance();
    for (auto& listener : listeners) {
        if (listener) bus.removeListener(listener);
        listener = nullptr;
    }
    std::lock_guard lock(mutex);
    sessions.clear();
}

} // namespace tacz::server::workbench
