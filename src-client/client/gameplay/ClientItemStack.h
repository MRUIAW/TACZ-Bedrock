#pragma once

#include <algorithm>
#include <memory>
#include <string>

#include "mc/deps/nbt/ByteTag.h"
#include "mc/deps/nbt/CompoundTag.h"
#include "mc/deps/nbt/CompoundTagVariant.h"
#include "mc/deps/nbt/ShortTag.h"
#include "mc/deps/nbt/StringTag.h"
#include "mc/world/item/ItemStack.h"

namespace tacz::client {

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
