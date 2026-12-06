#pragma once

#include <algorithm>
#include <memory>
#include <optional>
#include <string>

#include "ll/api/service/TargetedBedrock.h"

#include "mc/client/game/ClientInstance.h"
#include "mc/client/player/LocalPlayer.h"

#include "mc/deps/nbt/ByteTag.h"
#include "mc/deps/nbt/CompoundTag.h"
#include "mc/deps/nbt/CompoundTagVariant.h"
#include "mc/deps/nbt/ShortTag.h"
#include "mc/deps/nbt/StringTag.h"
#include "mc/world/item/ItemStack.h"
#include "mc/world/item/registry/ItemRegistryManager.h"
#include "mc/world/item/registry/ItemRegistryRef.h"
#include "mc/world/level/Level.h"

namespace tacz::client {

// Copying or building an ItemStack asserts unless an item registry is scoped on the thread.
// MinecraftGame::update scopes one only inside its own work; code that runs after it (the frame
// hook, ClientThreadExecutor tasks) scopes the client level's registry with this.
class ClientItemRegistryScope {
    std::optional<ItemRegistryManager::ScopedItemRegistry> mScope;

public:
    ClientItemRegistryScope() {
        auto  client = ll::service::getClientInstance();
        auto* player = client ? client->getLocalPlayer() : nullptr;
        if (!player) return;
        auto                               registry = player->getLevel().getItemRegistry();
        std::weak_ptr<ItemRegistry> const& weak     = registry.mWeakRegistry;
        if (!weak.expired()) mScope.emplace(weak);
    }
    ClientItemRegistryScope(ClientItemRegistryScope const&)            = delete;
    ClientItemRegistryScope& operator=(ClientItemRegistryScope const&) = delete;
};

// ItemStack::fromTag asserts on the client, so a saved stack (ItemStackBase::save) is rebuilt from its
// Name/Count/Damage/tag with reinit + setUserData, as the HUD does.
inline ItemStack stackFromSaved(CompoundTag const& saved) {
    ItemStack stack;
    auto      name = saved.mTags.find("Name");
    if (name == saved.mTags.end() || !name->second.is_string()) return stack;
    int   count = 1;
    short aux   = 0;
    if (auto it = saved.mTags.find("Count"); it != saved.mTags.end() && it->second.hold(Tag::Byte))
        count = static_cast<unsigned char>(it->second.get<ByteTag>().data);
    if (auto it = saved.mTags.find("Damage"); it != saved.mTags.end() && it->second.hold(Tag::Short))
        aux = it->second.get<ShortTag>().data;
    std::string const& id = name->second;
    stack.reinit(id, (std::max)(count, 1), aux);
    if (stack.isNull()) return stack;
    if (auto it = saved.mTags.find("tag"); it != saved.mTags.end() && it->second.is_object())
        stack.setUserData(it->second.get<CompoundTag>().clone());
    return stack;
}

inline ItemStack stackFromSavedNbt(std::string const& bytes) {
    if (bytes.empty()) return ItemStack{};
    auto tag = CompoundTag::fromBinaryNbt(bytes);
    return tag ? stackFromSaved(*tag) : ItemStack{};
}

} // namespace tacz::client
