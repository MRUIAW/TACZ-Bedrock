#pragma once
#include <algorithm>
#include <array>
#include <limits>
#include "pack/GunData.h"

namespace tacz::gun {
// Java AttachmentDataUtils: capacity is a replacement, never an addend.
inline int extendedMagLevel(int level) { return std::clamp(level,0,3); }
inline int attachmentCapacity(pack::GunData const& data,int level) {
    level=extendedMagLevel(level);
    if (!level || !data.extendedMagAmmoAmount || data.extendedMagAmmoAmount->size()<static_cast<size_t>(level))
        return data.ammoAmount;
    return std::max(1,(*data.extendedMagAmmoAmount)[level-1]);
}
struct MagazineExchange {
    int magazine=0,returned=0;
    std::optional<int> dummy;
};
inline MagazineExchange exchangeMagazine(int current,int capacity,bool creative,pack::FeedType feed,
    std::optional<int> dummy,std::optional<int> maxDummy={}) {
    MagazineExchange out{std::max(0,current),0,dummy};
    if (feed==pack::FeedType::Inventory) return out;
    if (creative) { out.magazine=capacity; return out; }
    out.magazine=0;
    if (feed==pack::FeedType::Fuel) return out;
    if (dummy) {
        auto sum=static_cast<int64_t>(std::max(0,*dummy))+std::max(0,current);
        out.dummy=static_cast<int>(std::min<int64_t>(sum,maxDummy ? std::max(0,*maxDummy) : std::numeric_limits<int>::max()));
    } else out.returned=std::max(0,current);
    return out;
}
} // namespace tacz::gun
