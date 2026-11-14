#pragma once
#include "gun/AttachmentEffects.h"
#include "gun/InstalledAttachments.h"
#include "pack/GunPackLoader.h"

namespace tacz::pack {
inline AttachmentDisplay const* installedScope(GunPackRegistry const& packs,gun::InstalledAttachments const& installed) {
    auto id=ResourceId::parse(installed[0]);
    auto entry=id ? packs.attachment(*id) : nullptr;
    return entry && (entry->index.type=="scope" || entry->index.type=="SCOPE") && entry->index.display
        ? packs.attachmentDisplay(*entry->index.display) : nullptr;
}
inline nlohmann::json const* attachmentEffectData(GunPackRegistry const& packs,GunData const& gun,
    gun::InstalledAttachments const& installed,size_t slot) {
    auto id=ResourceId::parse(installed[slot]);
    auto entry=id ? packs.attachment(*id) : nullptr;
    if (!entry || (entry->index.type!=gun::AttachmentTypes[slot].serialized
        && entry->index.type!=gun::AttachmentTypes[slot].constant)) return nullptr;
    if (gun.exclusiveAttachments.is_object()) {
        auto it=gun.exclusiveAttachments.find(id->toString());
        if (it!=gun.exclusiveAttachments.end() && it->is_object()) return &*it;
    }
    return &entry->data.raw;
}
inline int attachmentMagLevel(GunPackRegistry const& packs,GunData const& data,gun::InstalledAttachments const& installed) {
    auto raw=attachmentEffectData(packs,data,installed,5);
    if (!raw) return 0;
    auto it=raw->find("extended_mag_level");
    return it!=raw->end() && it->is_number_integer() ? gun::extendedMagLevel(it->get<int>()) : 0;
}
} // namespace tacz::pack
