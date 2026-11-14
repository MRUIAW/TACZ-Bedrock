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
inline std::vector<gun::StaticModifier> attachmentModifiers(GunPackRegistry const& packs,GunData const& data,
    gun::InstalledAttachments const& installed,std::string_view key,std::string_view legacy={}) {
    std::vector<gun::StaticModifier> result;
    for (size_t i=0;i<installed.size();++i) if (!installed[i].empty())
        if (auto raw=attachmentEffectData(packs,data,installed,i)) {
            auto modifier=gun::propertyModifier(*raw,key,legacy);
            // Inline scripts need Java's script engine; do not partially apply them.
            if (!modifier.scripted) result.push_back(modifier);
        }
    return result;
}
inline double attachmentProperty(GunPackRegistry const& packs,GunData const& data,gun::InstalledAttachments const& installed,
    double base,std::string_view key,std::string_view legacy={}) {
    return gun::evaluateModifiers(base,attachmentModifiers(packs,data,installed,key,legacy));
}
inline std::vector<gun::StaticModifier> attachmentRecoil(GunPackRegistry const& packs,GunData const& data,
    gun::InstalledAttachments const& installed,std::string_view axis) {
    std::vector<gun::StaticModifier> result;
    for (size_t i=0;i<installed.size();++i) if (!installed[i].empty())
        if (auto raw=attachmentEffectData(packs,data,installed,i)) {
            auto modern=gun::effectField(*raw,"recoil");
            gun::StaticModifier modifier;
            if (modern && !modern->is_null()) modifier=gun::staticModifier(gun::effectField(*modern,axis));
            else if (auto legacy=gun::effectField(*raw,"recoil_modifier"))
                modifier.percent=gun::effectNumber(gun::effectField(*legacy,axis),0);
            if (!modifier.scripted) result.push_back(modifier);
        }
    return result;
}
inline float attachmentFlashScale(GunPackRegistry const& packs,GunData const& data,gun::InstalledAttachments const& installed) {
    return gun::muzzleFlashScale(attachmentEffectData(packs,data,installed,1));
}
inline float attachmentInaccuracy(GunPackRegistry const& packs,GunData const& data,gun::InstalledAttachments const& installed,
    InaccuracyType type,float base) {
    auto key=type==InaccuracyType::Aim ? "aim_inaccuracy" : type==InaccuracyType::Sneak ? "sneak_inaccuracy"
        : type==InaccuracyType::Lie ? "lie_inaccuracy" : "inaccuracy";
    auto legacy=type==InaccuracyType::Aim || type==InaccuracyType::Sneak || type==InaccuracyType::Lie ? "" : "inaccuracy_addend";
    return static_cast<float>(attachmentProperty(packs,data,installed,base,key,legacy));
}
} // namespace tacz::pack
