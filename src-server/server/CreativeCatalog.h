#pragma once

#include <cstdint>
#include <deque>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "pack/GunPackLoader.h"
#include "pack/PackItems.h"

class Level;
#ifdef TACZ_CLIENT
class IClientInstance;
#endif

// Injects loaded gunpack guns, attachments, and ammo into Bedrock's vanilla
// Equipment creative tab via CreativeItemInitializer::initializeFromCraftingItemCatalog.
// Runs on Dedicated BDS and on the client-hosted integrated server.
// Installed in TaczMod::load() because BDS initializes CreativeItemRegistry
// before enableAllMods().
namespace tacz::server::creative {

struct CreativeSyncStats {
    size_t addedGroups       = 0;
    size_t removedGroups     = 0;
    size_t addedItems        = 0;
    size_t removedItems      = 0;
    size_t updatedIcons      = 0;
    size_t remainingGroups   = 0;
    size_t liveItems         = 0;
    size_t packetGroups      = 0;
    size_t packetEntries     = 0;
    size_t filteredEntries   = 0;
    size_t sentPlayers       = 0;
};

void load();
void disable();
CreativeSyncStats onGunPacksReloadedServer(Level& level);
std::string       describeServerCreativeRegistry(Level& level);
#ifdef TACZ_CLIENT
void        onGunPacksReloadedClient(IClientInstance& client);
std::string describeClientCreativeRegistry(IClientInstance& client);
#endif

struct CreativeGroupPrunePlan {
    std::vector<uint32_t>   keptItemIndexes;
    std::vector<uint32_t>   removedItemIndexes;
    std::optional<uint32_t> replacementIconItemIndex;
    bool                    shouldRemoveGroup = false;
};

struct CreativeGroupSyncPlan {
    struct EntrySlot {
        std::optional<uint32_t> reusedEntryIndex;
        size_t                  desiredItemIndex = 0;
    };
    std::vector<EntrySlot> slots;
    std::vector<uint32_t>  removedEntryIndexes;
    bool                   changed = false;
};

template <typename KeyFn>
[[nodiscard]] CreativeGroupSyncPlan planCreativeGroupSync(
    std::vector<uint32_t> const&    currentItemIndexes,
    KeyFn&&                         keyForExistingEntry,
    std::vector<std::string> const& desiredItemKeys
) {
    CreativeGroupSyncPlan plan;
    std::unordered_map<std::string, std::deque<uint32_t>> available;
    for (uint32_t const idx : currentItemIndexes) {
        if (auto key = keyForExistingEntry(idx); key && !key->empty()) {
            available[*key].push_back(idx);
        }
    }

    std::unordered_set<uint32_t> kept;
    plan.slots.reserve(desiredItemKeys.size());
    for (size_t i = 0; i < desiredItemKeys.size(); ++i) {
        auto it = available.find(desiredItemKeys[i]);
        if (it != available.end() && !it->second.empty()) {
            uint32_t const reused = it->second.front();
            it->second.pop_front();
            kept.insert(reused);
            plan.slots.push_back({reused, i});
        } else {
            plan.slots.push_back({std::nullopt, i});
            plan.changed = true;
        }
    }

    for (uint32_t const idx : currentItemIndexes) {
        if (!kept.contains(idx)) {
            plan.removedEntryIndexes.push_back(idx);
            plan.changed = true;
        }
    }

    if (!plan.changed) {
        if (plan.slots.size() != currentItemIndexes.size()) {
            plan.changed = true;
        } else {
            for (size_t i = 0; i < plan.slots.size(); ++i) {
                if (!plan.slots[i].reusedEntryIndex || *plan.slots[i].reusedEntryIndex != currentItemIndexes[i]) {
                    plan.changed = true;
                    break;
                }
            }
        }
    }
    return plan;
}

[[nodiscard]] inline bool isTaczCreativeGroupName(std::string_view name) noexcept {
    return name.starts_with("itemGroup.name.tacz_");
}

[[nodiscard]] inline bool isCreativeIdentityAlive(
    pack::GunPackRegistry const&             packs,
    std::optional<pack::ItemIdentity> const& identity
) {
    if (!identity) return false;
    switch (identity->kind) {
    case pack::ItemKind::Gun:
        return packs.gun(identity->id) != nullptr;
    case pack::ItemKind::Ammo:
        return packs.ammo(identity->id) != nullptr;
    case pack::ItemKind::Attachment: {
        auto const* attachment = packs.attachment(identity->id);
        return attachment != nullptr && !attachment->index.hidden;
    }
    }
    return false;
}

template <typename AlivePred>
[[nodiscard]] CreativeGroupPrunePlan planCreativeGroupPrune(
    std::vector<uint32_t> const& itemIndexes,
    AlivePred&&                  isEntryAlive,
    bool                         iconAlive
) {
    CreativeGroupPrunePlan plan;
    plan.keptItemIndexes.reserve(itemIndexes.size());
    for (uint32_t const idx : itemIndexes) {
        if (isEntryAlive(idx)) {
            plan.keptItemIndexes.push_back(idx);
        } else {
            plan.removedItemIndexes.push_back(idx);
        }
    }
    plan.shouldRemoveGroup = plan.keptItemIndexes.empty();
    if (!iconAlive && !plan.keptItemIndexes.empty()) {
        plan.replacementIconItemIndex = plan.keptItemIndexes.front();
    }
    return plan;
}

} // namespace tacz::server::creative
