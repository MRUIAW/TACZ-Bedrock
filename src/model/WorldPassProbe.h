#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <limits>
#include <glm/glm.hpp>

// TEMPORARY live-probe helpers. No production bullet-hole behavior.
namespace tacz::model::worldprobe {
inline constexpr uint16_t NoPbrTexture=65535;
// SingleBlock VS decodes bits 4..7 / 0..3 of round(UV1.y*65535) as sky/block.
// Bit 8 of each component is a tint flag: leave both clear for the alpha ramp.
inline constexpr uint16_t FullBrightPacked=0x00ff;
inline constexpr glm::vec2 singleBlockLightUV{0.f,float(FullBrightPacked)/65535.f};

// Named MeshContext flags are plain bool storage. Keep this helper game-independent
// so restoration on return/exception and pre-existing true flags can be tested.
class SingleBlockScope {
    bool& moving;
    bool& masked;
    bool previousMoving,previousMasked;
public:
    SingleBlockScope(bool& moving,bool& masked)
    : moving(moving),masked(masked),previousMoving(moving),previousMasked(masked) {
        moving=true; masked=false;
    }
    ~SingleBlockScope() { masked=previousMasked; moving=previousMoving; }
    SingleBlockScope(SingleBlockScope const&)=delete;
    SingleBlockScope& operator=(SingleBlockScope const&)=delete;
};
struct Window {
    uint64_t frames=0, calls=0, minimum=std::numeric_limits<uint64_t>::max(), maximum=0;
    uint64_t firstPersonFrames=0, sharedFrames=0, missingFrames=0;
    void add(uint64_t count,bool firstPerson) {
        ++frames; calls+=count; minimum=std::min(minimum,count); maximum=std::max(maximum,count);
        firstPersonFrames+=firstPerson; sharedFrames+=firstPerson && count!=0; missingFrames+=count==0;
    }
    double mean() const { return frames ? double(calls)/double(frames) : 0; }
};
struct Counter {
    uint64_t frame=0, calls=0;
    bool active=false, firstPerson=false;
    Window window;
    void advance(uint64_t id) {
        if (active && id==frame) return;
        if (active) window.add(calls,firstPerson);
        frame=id; calls=0; firstPerson=false; active=true;
    }
    void effect(uint64_t id) { advance(id); ++calls; }
    void gun(uint64_t id) { advance(id); firstPerson=true; }
    Window take() { auto result=window; window={}; return result; }
};
inline std::array<uint8_t,64*4> gradient() {
    std::array<uint8_t,64*4> rgba{};
    for (size_t x=0;x<64;++x) {
        rgba[x*4]=255; rgba[x*4+1]=180; rgba[x*4+2]=64;
        rgba[x*4+3]=static_cast<uint8_t>(x*255/63);
    }
    return rgba;
}
// Horizontal eye-height placement: look level during the live test. Geometry faces
// the eye and remains 1x1 world units, regardless of camera pitch/FOV.
inline std::array<glm::vec3,4> quad(glm::vec3 eye,glm::vec3 forward,int layer) {
    forward.y=0;
    float length=glm::length(forward);
    forward=length>0.0001f ? forward/length : glm::vec3{0,0,1};
    auto right=glm::cross(forward,glm::vec3{0,1,0});
    auto center=eye+forward*2.f+right*(1.2f*layer);
    auto r=right*.5f, u=glm::vec3{0,.5f,0};
    return {center-r-u,center+r-u,center+r+u,center-r+u};
}
} // namespace tacz::model::worldprobe
