#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace tacz::gun::tracer {
// Per living entity and pellet; the caller clears on Java initialData/draw.
// Disabled ammo never counts.
// Unsigned wrap is defined; unlike Java int overflow there is no signed UB.
inline bool next(uint64_t& shootCount,int interval) {
    if (interval<0) return false;
    ++shootCount;
    return shootCount%(uint64_t(interval)+1)==0;
}
struct Beam { double length=0,width=0; bool visible=false; };
inline Beam beam(int age,double distance,double speed,bool ownFirstPerson,double size=1,double gateDistance=-1) {
    if (ownFirstPerson || age<0 || !std::isfinite(distance) || !std::isfinite(speed) ||
        !std::isfinite(size) || distance<0 || speed<0 || size<=0) return {};
    Beam b{std::min(.85*speed,.8*distance),.005*size*std::max(1.,distance/3.5),false};
    if (gateDistance<0) gateDistance=distance;
    b.visible=std::isfinite(gateDistance) && (age>=5 || gateDistance>2) && b.length>0;
    return b;
}
} // namespace tacz::gun::tracer
