#include <doctest/doctest.h>
#include <fstream>
#include <limits>
#include <nlohmann/json.hpp>
#include "model/ParticleProbe.h"

namespace p=tacz::model::particleprobe;
TEST_CASE("particle probe window cancellation spacing and both expiry clocks") {
    p::Window w; CHECK_FALSE(w.due(0,0));
    w.arm(10,1000,4,false); CHECK(w.due(10,1000)); ++w.index;
    CHECK_FALSE(w.due(14,1200)); CHECK(w.due(15,1250)); ++w.index;
    w.clear(); CHECK_FALSE(w.due(100,6000)); // stop/reload/world cancellation uses this
    w.arm(100,6000,4,true); CHECK(w.due(100,6000)); ++w.index;
    CHECK_FALSE(w.due(119,6950)); CHECK(w.due(120,7000));
    CHECK_FALSE(w.expired(299,15999)); CHECK(w.expired(300,15999)); CHECK(w.expired(299,16000));
    CHECK_FALSE(w.due(299,16000)); CHECK_FALSE(w.due(300,15999));
    w.arm(1000,20000,4,true);
    for (unsigned i=0;i<4;++i) { CHECK(w.due(1000+i*20,20000+i*1000)); ++w.index; }
    CHECK_FALSE(w.due(1080,24000)); CHECK_FALSE(w.expired(1080,24000)); // retain observations until expiry
}
TEST_CASE("particle probe rejects unbounded and nonfinite inputs") {
    p::Config c; CHECK(p::valid(c));
    c.count=0; CHECK_FALSE(p::valid(c)); c.count=9; CHECK_FALSE(p::valid(c)); c.count=8;
    c.life=5.01; CHECK_FALSE(p::valid(c)); c.life=.24; CHECK_FALSE(p::valid(c)); c.life=5;
    c.fade=6; CHECK_FALSE(p::valid(c)); c.fade=0; CHECK_FALSE(p::valid(c)); c.fade=3;
    c.offset={64,0,0}; CHECK(p::valid(c)); c.offset.y=1; CHECK_FALSE(p::valid(c)); c.offset={};
    c.velocity={4,0,0}; CHECK(p::valid(c)); c.velocity.z=.1; CHECK_FALSE(p::valid(c)); c.velocity={};
    c.acceleration={0,-2,0}; CHECK(p::valid(c)); c.acceleration.y=-2.01; CHECK_FALSE(p::valid(c)); c.acceleration={};
    c.spread=-.1; CHECK_FALSE(p::valid(c)); c.spread=.251; CHECK_FALSE(p::valid(c));
    c.spread=std::numeric_limits<double>::quiet_NaN(); CHECK_FALSE(p::valid(c)); c.spread=.1;
    for (int i=0;i<3;++i) {
        c.velocity[i]=std::numeric_limits<double>::infinity(); CHECK_FALSE(p::valid(c)); c.velocity[i]=0;
        c.acceleration[i]=std::numeric_limits<double>::quiet_NaN(); CHECK_FALSE(p::valid(c)); c.acceleration[i]=0;
        c.offset[i]=std::numeric_limits<double>::infinity(); CHECK_FALSE(p::valid(c)); c.offset[i]=0;
    }
}
TEST_CASE("particle probe budget survives stop world changes pauses and repeated windows") {
    p::Budget budget; CHECK(budget.available(8));
    for (unsigned i=1;i<=8;++i) CHECK(budget.reserve(100,5000)==i);
    CHECK_FALSE(budget.available(1)); CHECK(budget.reserve(100,5000)==0);
    budget.retire(259,13000); CHECK(budget.size()==8); // simulation paused
    budget.retire(260,12999); CHECK(budget.size()==8); // fast client ticks
    budget.retire(260,13000); CHECK(budget.size()==0); CHECK(budget.available(8));
    for (unsigned window=1;window<8;++window) {
        for (unsigned i=1;i<=8;++i) CHECK(budget.reserve(window*200,window*10000)==window*8+i);
        budget.retire(window*200+160,window*10000+8000);
    }
    CHECK(budget.size()==0); CHECK_FALSE(budget.available(1)); CHECK(budget.reserve(999999,999999)==0);
    // Lifetime retirement never resets process creation quota or token identities.
}
TEST_CASE("particle probe Gaussian units gravity and continuous Java fade have explicit expectations") {
    p::Config c; auto v=p::velocity(c,{1,-2,3});
    CHECK(v.x==doctest::Approx(.1)); CHECK(v.y==doctest::Approx(-.2)); CHECK(v.z==doctest::Approx(.3));
    CHECK(p::displacement({0,0,0},c.acceleration,5).y==doctest::Approx(-.015));
    CHECK(p::displacement({0,.04,0},c.acceleration,5).y==doctest::Approx(.185));
    CHECK(p::alpha(0,5,3)==doctest::Approx(.95)); CHECK(p::alpha(2,5,3)==doctest::Approx(.95));
    CHECK(p::alpha(4,5,3)==doctest::Approx(.35)); CHECK(p::alpha(5,5,3)==doctest::Approx(.05));
    CHECK(p::alpha(10,5,3)==doctest::Approx(.05));
    for (unsigned i=0;i<4;++i) {
        constexpr double expected[]={4,31,33,48};
        auto offset=p::distanceOffset({0,0,2},i);
        CHECK(offset==glm::dvec3(0,0,expected[i]));
        CHECK((glm::dot(offset,offset)>32*32)==(i>=2));
    }
}
TEST_CASE("particle probe RP contract is isolated instant once blend with bounded lifetime") {
    std::ifstream file(std::string(TACZ_PROJECT_DIR)+"/packs/resource_packs/tacz_rp/particles/tacz/smoke_probe.particle.json");
    REQUIRE(file.good()); auto j=nlohmann::json::parse(file);
    auto const& effect=j.at("particle_effect");
    CHECK(effect.at("description").at("identifier")==p::Effect);
    CHECK(effect.at("description").at("basic_render_parameters").at("material")=="particles_blend");
    CHECK(effect.at("description").at("basic_render_parameters").at("texture")=="textures/particle/campfire_smoke");
    auto const& c=effect.at("components");
    CHECK(c.at("minecraft:emitter_rate_instant").at("num_particles")==1);
    CHECK(c.at("minecraft:emitter_lifetime_once").at("active_time")==.05);
    CHECK_FALSE(c.contains("minecraft:emitter_rate_manual")); CHECK_FALSE(c.contains("minecraft:emitter_rate_steady"));
    CHECK_FALSE(c.contains("minecraft:emitter_lifetime_looping"));
    CHECK(c.at("minecraft:particle_initial_speed").size()==3);
    CHECK(c.at("minecraft:particle_lifetime_expression").at("max_lifetime")=="math.clamp(variable.tacz_probe_life, 0.25, 5)");
    auto const& billboard=c.at("minecraft:particle_appearance_billboard");
    CHECK(billboard.at("size")[0]==billboard.at("size")[1]);
    CHECK(billboard.at("size")[0].get<std::string>().find("particle_random_1")!=std::string::npos);
    CHECK_FALSE(c.contains("minecraft:particle_motion_collision"));
    // This validates the shipped resource contract, not native schema parsing,
    // Molang execution, live emitter reclamation, or framebuffer visibility.
}
