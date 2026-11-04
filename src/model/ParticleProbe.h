#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <deque>
#include <glm/glm.hpp>

namespace tacz::model::particleprobe {
inline constexpr char Effect[]="tacz:smoke_probe";
inline constexpr char Token[]="variable.tacz_probe_token";
inline constexpr unsigned Maximum=8;
inline constexpr unsigned ProcessMaximum=64;
inline constexpr uint32_t LastToken=16777215; // exact integer in a Molang float
struct Config {
    glm::dvec3 offset{2,1,0},velocity{0},acceleration{0,-.0012,0};
    double life=5,fade=3,spread=.1; // seconds, seconds, blocks/second Gaussian sigma
    unsigned count=4;
    bool distance=false;
};
inline bool finite(glm::dvec3 v) { return std::isfinite(v.x)&&std::isfinite(v.y)&&std::isfinite(v.z); }
inline bool valid(Config const& c) {
    return finite(c.offset)&&finite(c.velocity)&&finite(c.acceleration)
        && glm::length(c.offset)<=64 && glm::length(c.velocity)<=4 && glm::length(c.acceleration)<=2
        && std::isfinite(c.life)&&c.life>=.25&&c.life<=5
        && std::isfinite(c.fade)&&c.fade>=.05&&c.fade<=c.life
        && std::isfinite(c.spread)&&c.spread>=0&&c.spread<=.25
        && c.count>=1&&c.count<=Maximum;
}
inline glm::dvec3 velocity(Config const& c,glm::dvec3 gaussian) { return c.velocity+c.spread*gaussian; }
inline double alpha(double age,double life,double fade) {
    return .05+.9*std::clamp((life-age)/fade,0.,1.);
}
inline glm::dvec3 displacement(glm::dvec3 velocity,glm::dvec3 acceleration,double seconds) {
    return velocity*seconds+.5*acceleration*seconds*seconds;
}
inline glm::dvec3 distanceOffset(glm::dvec3 direction,unsigned index) {
    constexpr double distances[]={4,31,33,48};
    return glm::normalize(direction)*distances[std::min(index,3u)];
}
struct Window {
    uint64_t startTick=0;
    int64_t startMs=0;
    unsigned count=0,index=0,spacing=5;
    void arm(uint64_t tick,int64_t ms,unsigned amount,bool distance) {
        startTick=tick; startMs=ms; count=amount; index=0; spacing=distance?20:5;
    }
    void clear() { count=0; }
    bool expired(uint64_t tick,int64_t ms) const { return tick-startTick>=200||ms-startMs>=10000; }
    bool due(uint64_t tick,int64_t ms) const {
        return index<count&&!expired(tick,ms)&&tick>=startTick+index*spacing;
    }
};
// A reservation is a requested emitter, never a claim of native liveness. Both
// clocks must advance: a pause cannot retire budget while native particles sleep.
// Lifecycle cancellation deliberately preserves these scalar reservations.
class Budget {
    struct Lease { uint64_t tick; int64_t ms; };
    std::deque<Lease> leases;
    uint32_t token=0;
public:
    void retire(uint64_t tick,int64_t ms) {
        std::erase_if(leases,[=](Lease const& e){return tick>=e.tick+160&&ms>=e.ms+8000;});
    }
    bool available(unsigned count) const {
        return count>=1&&count<=Maximum&&leases.size()+count<=Maximum&&token<=ProcessMaximum-count;
    }
    uint32_t reserve(uint64_t tick,int64_t ms) {
        if (!available(1)) return 0;
        leases.push_back({tick,ms}); return ++token;
    }
    size_t size() const { return leases.size(); }
    unsigned total() const { return token; }
};
} // namespace tacz::model::particleprobe
