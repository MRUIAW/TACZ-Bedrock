#include <doctest/doctest.h>
#include "model/WorldPassProbe.h"
#include "model/PackedUV.h"

using namespace tacz::model::worldprobe;
TEST_CASE("temporary world probe counts complete frames including zero calls and hook order") {
    Counter counter;
    counter.advance(10);
    counter.effect(10); counter.effect(10); counter.gun(10);
    counter.advance(11); // no world effects, but first-person ran
    counter.gun(11);
    counter.advance(12);
    counter.gun(12); counter.effect(12); // opposite hook order
    counter.advance(13);
    auto window=counter.take();
    CHECK(window.frames==3); CHECK(window.calls==3);
    CHECK(window.minimum==0); CHECK(window.maximum==2); CHECK(window.mean()==1);
    CHECK(window.firstPersonFrames==3); CHECK(window.sharedFrames==2); CHECK(window.missingFrames==1);
    CHECK(counter.take().frames==0);
    counter=Counter{}; counter.advance(1); counter.advance(2);
    CHECK(counter.take().minimum==0);
}
TEST_CASE("temporary probe RGBA ramp retains fractional alpha and opaque colour") {
    auto pixels=gradient();
    CHECK(pixels[3]==0); CHECK(pixels.back()==255);
    for (size_t x=0;x<64;++x) {
        CHECK(pixels[x*4]==255); CHECK(pixels[x*4+1]==180); CHECK(pixels[x*4+2]==64);
        if (x>0) CHECK(pixels[x*4+3]>pixels[(x-1)*4+3]);
    }
}
TEST_CASE("temporary probe quads are metre sized at eye height with right offset and correct winding") {
    glm::vec3 eye{12,70,-14};
    for (auto forward : {glm::vec3{0,0,1},glm::vec3{1,.7f,0},glm::vec3{0,1,0}}) {
        auto a=quad(eye,forward,0), b=quad(eye,forward,1), c=quad(eye,forward,2);
        auto center=(a[0]+a[2])*.5f;
        CHECK(glm::length(center-eye)==doctest::Approx(2));
        CHECK(center.y==eye.y);
        CHECK(glm::length(a[1]-a[0])==doctest::Approx(1));
        CHECK(glm::length(a[3]-a[0])==doctest::Approx(1));
        CHECK(glm::length(b[0]-a[0])==doctest::Approx(1.2));
        CHECK(glm::length(c[0]-b[0])==doctest::Approx(1.2));
        CHECK(glm::length(c[0]-a[0])==doctest::Approx(2.4));
        CHECK(glm::dot(glm::cross(a[1]-a[0],a[3]-a[0]),eye-center)>0);
    }
}
TEST_CASE("temporary SingleBlock probe supplies full light no PBR sentinel and restores scoped flags") {
    CHECK(NoPbrTexture==65535);
    auto packed=static_cast<uint16_t>(std::round(singleBlockLightUV.y*65535.f));
    CHECK(packed==255);
    CHECK(tacz::model::packUV16(singleBlockLightUV.y)==255);
    CHECK(((packed>>4)&15)==15);
    CHECK((packed&15)==15);
    CHECK((packed&256)==0);
    CHECK(singleBlockLightUV.x==0);
    for (bool oldMoving:{false,true}) for (bool oldMasked:{false,true}) {
        bool moving=oldMoving,masked=oldMasked;
        {
            SingleBlockScope scope(moving,masked);
            CHECK(moving); CHECK_FALSE(masked);
        }
        CHECK(moving==oldMoving); CHECK(masked==oldMasked);
        try {
            SingleBlockScope scope(moving,masked);
            CHECK(moving); CHECK_FALSE(masked);
            throw 1;
        } catch (int) {}
        CHECK(moving==oldMoving); CHECK(masked==oldMasked);
    }
}
