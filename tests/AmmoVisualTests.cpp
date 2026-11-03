#include <doctest/doctest.h>
#include "model/AmmoVisual.h"
#include "pack/AmmoVisualAssets.h"
#include "pack/GunPackParser.h"

namespace a=tacz::model::ammo;
namespace {
namespace pack=tacz::pack;
class AmmoSource final:public pack::PackSource {
public:
    std::map<std::string,std::string> files;
    std::string label="synthetic ammo visuals";
    std::string const& name() const override { return label; }
    std::vector<std::string> list(std::string_view prefix) const override {
        std::vector<std::string> result;
        for (auto const& [path,text]:files) if (path.starts_with(prefix)) result.push_back(path);
        return result;
    }
    std::optional<std::string> read(std::string_view path) const override {
        if (path=="gunpack.meta.json") return R"({"namespace":"fixture"})";
        auto it=files.find(std::string(path)); return it==files.end() ? std::nullopt : std::optional(it->second);
    }
};
pack::GunPackRegistry ammoAssets(nlohmann::json ammo,nlohmann::json gun=nlohmann::json::object(),bool geometry=true,bool texture=true,bool legacy=false) {
    auto source=std::make_unique<AmmoSource>();
    source->files={
        {"data/fixture/index/guns/tool.json",R"({"name":"tool","type":"rifle","display":"fixture:tool","data":"fixture:tool"})"},
        {"data/fixture/data/guns/tool.json",R"({"ammo":"fixture:round","ammo_amount":30,"bolt":"closed_bolt","rpm":600,"bullet":{"damage":1},"reload":{"type":"magazine"},"fire_mode":["semi"]})"},
        {"data/fixture/index/ammo/round.json",R"({"display":"fixture:round","stack_size":30})"},
        {"assets/fixture/display/guns/tool.json",gun.dump()},
        {"assets/fixture/display/ammo/round.json",ammo.dump()}
    };
    if (geometry) source->files["assets/fixture/geo_models/projectile.json"]=legacy
        ? R"({"format_version":"1.10.0","geometry.model":{"texturewidth":16,"textureheight":16,"bones":[{"name":"ground","pivot":[0,0,0],"cubes":[{"origin":[0,0,0],"size":[1,1,1],"uv":[0,0]}]}]}})"
        : R"({"format_version":"1.12.0","minecraft:geometry":[{"description":{"texture_width":16,"texture_height":16},"bones":[{"name":"ground","pivot":[0,0,0],"cubes":[{"origin":[0,0,0],"size":[1,1,1],"uv":[0,0]}]}]}]})";
    if (texture) source->files["assets/fixture/textures/projectile.png"]="synthetic image (native decoder is not a unit test dependency)";
    std::vector<std::unique_ptr<pack::PackSource>> sources; sources.push_back(std::move(source));
    pack::GunPackRegistry result; result.load(std::move(sources),[](auto const&){},[](auto const&){}); return result;
}
a::Message visualIdentity() {
    a::Message m; m.ammo="fixture:round"; m.gun="fixture:tool"; m.display="fixture:tool"; return m;
}
nlohmann::json entity() { return {{"model","fixture:projectile"},{"texture","fixture:projectile"}}; }
}
TEST_CASE("ammo companion is versioned independently of bullet drive") {
    a::Message m; m.serial=7; m.runtime=9; m.unique=-12; m.owner=-13; m.dimension=2;
    m.age=4; m.life=80; m.ammo="synthetic:round"; m.gun="synthetic:launcher";
    m.display="other:variant"; m.velocity={1,-2,3};
    auto encoded=a::encode(m); auto decoded=a::decode(encoded); REQUIRE(decoded);
    CHECK(decoded->serial==7); CHECK(decoded->owner==-13); CHECK(decoded->ammo==m.ammo);
    CHECK(decoded->gun==m.gun); CHECK(decoded->display==m.display); CHECK(decoded->velocity==m.velocity);
    auto j=nlohmann::json::parse(encoded); j["v"]=2; CHECK_FALSE(a::decode(j.dump()));
    j["v"]=1; j["velocity"]={1,2}; CHECK_FALSE(a::decode(j.dump()));
    CHECK_FALSE(a::decode("")); CHECK_FALSE(a::decode(std::string(16385,'x')));
    CHECK_FALSE(a::decode("{\"v\":1}"));
}
TEST_CASE("ammo Java rotation and pose") {
    CHECK(a::lightProbe({1,2,3}).y==doctest::Approx(2.+double(.0625f*.85f)));
    a::Rotation r; r.launch({1,0,0}); CHECK(r.yaw==doctest::Approx(90)); CHECK(r.pitch==0);
    r.launch({0,1,0}); CHECK(r.pitch==doctest::Approx(90));
    r.launch({0,-1,0}); CHECK(r.pitch==doctest::Approx(-90));
    r.launch({0,0,1}); auto p=a::pose(r,.5f)*glm::vec4(1,0,0,1);
    CHECK(p.x==doctest::Approx(1)); CHECK(p.y==doctest::Approx(1.5)); CHECK(p.z==doctest::Approx(0).epsilon(.000001));
    CHECK(a::smoothRotation(179,-179)==doctest::Approx(-180.6));
    r.launch({1,0,0}); r.tick({0,0,1}); CHECK(r.yaw==doctest::Approx(72)); CHECK(r.previousYaw==90);
}
TEST_CASE("ammo particles preserve the two Java branches and units") {
    a::ParticleConfig p; p.count=0; p.delta={1,2,3}; p.speed=.5; p.lifetime=50;
    auto zero=a::zeroCandidate(p,{0,0,0}); CHECK(zero.position==glm::dvec3(0));
    CHECK(zero.velocity==glm::dvec3(.5,1,1.5)); CHECK(a::bulletBudget(p)==50);
    p.count=4; auto c=a::randomCandidate(p,{1,2,3},{10,20,30},.25,{1,-1,2},{-2,0,3});
    CHECK(c.position==glm::dvec3(4.5,5,16.5)); CHECK(c.velocity==glm::dvec3(-1,0,1.5));
    CHECK(a::bulletBudget(p)==200);
    CHECK_FALSE(a::outsideOwner({{3,0,0},{}},glm::dvec3(0)));
    CHECK(a::outsideOwner({{3.001,0,0},{}},glm::dvec3(0)));
    CHECK(a::outsideOwner({{},{}},std::nullopt));
    CHECK(a::bedrockParticle("unknown:example").empty());
    CHECK(a::bedrockParticle("smoke")=="minecraft:basic_smoke_particle");
    CHECK(a::bedrockParticle("mycelium")=="minecraft:mycelium_dust_particle");
    CHECK(a::bedrockParticle("campfire_signal_smoke")=="minecraft:campfire_tall_smoke_particle");
}
TEST_CASE("ammo reservation bounds are explicit and clear on lifecycle") {
    a::Reservations r; CHECK(r.available(1,2)); r.added(1,0,20); r.added(1,0,20);
    CHECK_FALSE(r.available(1,2)); CHECK(r.available(2,2));
    r.retire(20); CHECK(r.size()==2); r.retire(21); CHECK(r.size()==0);
    for (uint64_t i=0;i<a::GlobalMaximum;++i) r.added(i,0,10);
    CHECK_FALSE(r.available(123456,100)); r.clear(); CHECK(r.size()==0); CHECK(r.available(1,2));
}
TEST_CASE("ammo rejection diagnostics separate reservation distance and native stages") {
    a::EmissionCounts c; c.appended=29; c.reservation=2;
    c.rejected(false,true); c.rejected(false,false); c.rejected(true,false);
    c.rejected(true,true); // observed initializer entry takes priority over the distance probe
    CHECK(c.appended==29); CHECK(c.distance==1); CHECK(c.upstream==1);
    CHECK(c.initializer==2); CHECK(c.reservation==2); CHECK(c.rejected()==6);
}
TEST_CASE("ammo distance diagnostic mirrors native radius without changing candidates") {
    CHECK(a::particleRadius(2,0)==32.f); CHECK(a::particleRadius(2,1)==40.f);
    CHECK(a::particleRadius(6,.5f)==40.f); CHECK(a::particleRadius(32,1)==64.f);
    a::ParticleConfig p; p.count=10;
    auto c=a::randomCandidate(p,{24,0,0},{8,0,0},.99,{0,0,0},{0,0,0});
    CHECK(c.position.x==doctest::Approx(31.92));
    // A camera behind the launch origin can reject a candidate in the age-three segment.
    auto distance=glm::length(c.position-glm::dvec3(-1,0,0));
    CHECK(distance>a::particleRadius(8,0));
    CHECK(a::outsideOwner(c,glm::dvec3(0)));
}
TEST_CASE("ammo entity selection is optional and supports shared legacy geometry") {
    auto m=visualIdentity();
    for (bool legacy:{false,true}) {
        auto packs=ammoAssets({{"entity",entity()}},nlohmann::json::object(),true,true,legacy);
        auto selected=tacz::pack::ammoVisualAssets(packs,m);
        REQUIRE(selected.gunResolved); REQUIRE(selected.model); REQUIRE(selected.texture);
        auto loaded=tacz::pack::loadAmmoModel(packs,selected); CHECK(loaded.vertices.size()==24); CHECK_FALSE(loaded.png.empty());
    }
    auto absent=ammoAssets(nlohmann::json::object());
    auto selected=tacz::pack::ammoVisualAssets(absent,m); CHECK_FALSE(selected.entityDeclared); CHECK_FALSE(selected.model);
    auto missingModel=ammoAssets({{"entity",entity()}},nlohmann::json::object(),false,true);
    CHECK_THROWS(tacz::pack::loadAmmoModel(missingModel,tacz::pack::ammoVisualAssets(missingModel,m)));
    auto missingTexture=ammoAssets({{"entity",entity()}},nlohmann::json::object(),true,false);
    CHECK_THROWS(tacz::pack::loadAmmoModel(missingTexture,tacz::pack::ammoVisualAssets(missingTexture,m)));
    m.gun="fixture:absent"; m.display="fixture:absent";
    CHECK_FALSE(tacz::pack::ammoVisualAssets(absent,m).gunResolved);
}
TEST_CASE("ammo gun particle overrides even when unsupported and without suppressing entity") {
    auto m=visualIdentity();
    auto ammo=nlohmann::json{{"entity",entity()},{"particle",{{"name","smoke"},{"count",0}}}};
    auto packs=ammoAssets(ammo,{{"particle",{{"name","unknown:unsupported"},{"life_time",50}}}});
    auto selected=tacz::pack::ammoVisualAssets(packs,m); REQUIRE(selected.particle); CHECK(selected.model);
    CHECK(selected.particle->name=="unknown:unsupported"); CHECK(a::bedrockParticle(selected.particle->name).empty());
    auto invalid=ammoAssets(ammo,{{"particle",{{"name",42}}}});
    auto broken=tacz::pack::ammoVisualAssets(invalid,m); CHECK(broken.particleDeclared); CHECK_FALSE(broken.particle); CHECK(broken.model);
    auto fallback=ammoAssets(ammo); auto f=tacz::pack::ammoVisualAssets(fallback,m);
    REQUIRE(f.particle); CHECK(f.particle->count==0); CHECK(f.particle->name=="smoke");
}
