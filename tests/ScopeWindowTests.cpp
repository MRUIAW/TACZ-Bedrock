#include <doctest/doctest.h>
#include <glm/gtc/matrix_transform.hpp>
#include <filesystem>
#include "model/ScopeWindow.h"
#include "model/RigidGunModel.h"
#include "pack/AttachmentAssets.h"
#include "pack/GunPackParser.h"

using namespace tacz;
namespace {
using namespace model::scope;
Polygon square(double a,double b) { return {{a,a},{b,a},{b,b},{a,b}}; }
double area(Polygon const& p) {
    double a=0;
    for (size_t i=0;i<p.size();++i) a+=p[i].x*p[(i+1)%p.size()].y-p[i].y*p[(i+1)%p.size()].x;
    return std::abs(a)*.5;
}
double area(Window const& w) { double a=0; for (auto const& p:w) a+=area(p); return a; }
std::vector<model::Vertex> quad(float z=.5f) {
    return {{{-1,-1,z},{0,0},{0,0,1}},{{1,-1,z},{1,0},{0,0,1}},
        {{1,1,z},{1,1},{0,0,1}},{{-1,1,z},{0,1},{0,0,1}}};
}
double meshArea(std::vector<model::Vertex> const& v) { return area(projectQuads(v,glm::mat4(1))); }
}
TEST_CASE("Scope polygon intersection and difference conserve area table") {
    struct Case { Polygon mask; double intersection; };
    for (auto const& c:std::vector<Case>{{{},0},{square(2,3),0},{square(-2,2),4},
        {square(-.5,.5),1},{square(0,2),1},{{{-1,-1},{1,-1},{1,1}},2},
        {{{-1,-1},{-1,1},{1,1},{1,-1}},4},{{{0,0},{0,0},{0,0}},0}}) {
        CAPTURE(c.intersection);
        auto intersection=intersect(square(-1,1),c.mask);
        auto diff=difference(square(-1,1),c.mask);
        CHECK(area(intersection)==doctest::Approx(c.intersection));
        CHECK(area(diff)==doctest::Approx(4-c.intersection));
    }
}
TEST_CASE("Scope CPU triangle difference preserves local UV and normal attributes") {
    for (auto mask:Window{square(-.5,.5),square(0,2),square(-2,2),square(2,3)}) {
        auto c=subtract(quad(),glm::mat4(1),{mask});
        CHECK(meshArea(c.untouched)+meshArea(c.clipped)==doctest::Approx(4-area(intersect(square(-1,1),mask))));
        for (auto const* v:{&c.untouched,&c.clipped}) for (auto const& p:*v) {
            CHECK(p.uv.x==doctest::Approx((p.pos.x+1)*.5));
            CHECK(p.uv.y==doctest::Approx((p.pos.y+1)*.5));
            CHECK(p.normal==glm::vec3(0,0,1));
        }
    }
}
TEST_CASE("Scope overlapping ocular polygons subtract union once") {
    auto a=subtract(quad(),glm::mat4(1),{square(-.5,.5),square(-.5,.5)});
    CHECK(meshArea(a.untouched)+meshArea(a.clipped)==doctest::Approx(3));
}
TEST_CASE("Scope empty window leaves triangles and all cover removes triangles") {
    auto empty=subtract(quad(),glm::mat4(1),{});
    CHECK(empty.stats.intersecting==0); CHECK(empty.clipped.empty()); CHECK(meshArea(empty.untouched)==doctest::Approx(4));
    auto full=subtract(quad(),glm::mat4(1),{square(-2,2)});
    CHECK(full.untouched.empty()); CHECK(full.clipped.empty()); CHECK(full.stats.intersecting==2);
}
TEST_CASE("Scope degenerate triangles do not emit invalid faces") {
    auto v=quad(); for (auto& p:v) p.pos={0,0,.5};
    auto c=subtract(v,glm::mat4(1),{square(-1,1)});
    CHECK(c.clipped.empty()); CHECK(c.untouched.empty()); CHECK(projectQuads(v,glm::mat4(1)).empty());
}
TEST_CASE("Scope w nonpositive and behind near plane are rejected before division") {
    for (float z:{-1.f,0.f}) {
        auto projection=glm::mat4(1); projection[3][3]=z;
        auto c=subtract(quad(),projection,{square(-1,1)});
        CHECK(c.clipped.empty()); CHECK(c.untouched.empty()); CHECK(projectQuads(quad(),projection).empty());
    }
    CHECK(projectQuads(quad(-.5),glm::mat4(1)).empty());
}
TEST_CASE("Scope triangles crossing near plane retain finite UVs and valid depth") {
    auto v=quad(); v[0].pos.z=v[3].pos.z=-.5;
    auto c=subtract(v,glm::mat4(1),{});
    CHECK(meshArea(c.clipped)==doctest::Approx(2));
    for (auto const& p:c.clipped) { CHECK(p.pos.z>=-1e-6); CHECK(std::isfinite(p.uv.x)); CHECK(p.uv.x==doctest::Approx((p.pos.x+1)*.5)); }
}
TEST_CASE("Scope perspective intersections use homogeneous interpolation") {
    auto v=quad(); v[0].pos.z=v[3].pos.z=.2; v[1].pos.z=v[2].pos.z=.8;
    auto projection=glm::mat4(1); projection[2][3]=1;
    auto c=subtract(v,projection,{square(-.25,.25)});
    REQUIRE_FALSE(c.clipped.empty());
    for (auto const& p:c.clipped) {
        CHECK(p.uv.x==doctest::Approx((p.pos.x+1)*.5));
        CHECK(p.uv.y==doctest::Approx((p.pos.y+1)*.5));
        CHECK(p.pos.z==doctest::Approx(.5+.3*p.pos.x));
    }
}
TEST_CASE("Scope eye box uses Java origin radius and ninety view-space segments") {
    auto projection=glm::mat4(1); projection[2][3]=-1; projection[3][3]=0;
    CHECK(eyeBox({0,0,0},projection,0).empty());
    for (float p:{.25f,.5f,1.f}) {
        auto circle=eyeBox({.001f,.002f,-1},projection,p);
        REQUIRE(circle.size()==90);
        CHECK(circle[0].x==doctest::Approx(.016+80*p/90));
        CHECK(circle[0].y==doctest::Approx(.032));
    }
}
TEST_CASE("Scope invalid projection safely yields empty contour") {
    auto m=glm::mat4(1); m[0][0]=std::numeric_limits<float>::quiet_NaN();
    CHECK(projectQuads(quad(),m).empty());
}
TEST_CASE("Scope window intersection handles empty eye box") {
    CHECK(intersect(Window{square(-1,1)},Polygon{}).empty());
    CHECK(area(intersect(Window{square(-1,1)},square(0,2)))==doctest::Approx(1));
}
TEST_CASE("Scope ACOG reference restores ocular0 and classifies body without deleting subtrees") {
    auto root=std::filesystem::path(TACZ_PROJECT_DIR)/"_reference/TACZ-1.2.0/src/main/resources/assets/tacz/custom/tacz_default_gun";
    std::vector<std::unique_ptr<pack::PackSource>> sources; sources.push_back(pack::openFolderPack(root));
    pack::GunPackRegistry packs; packs.load(std::move(sources),[](auto const&){},[](auto const&){});
    auto loaded=pack::loadAttachmentAssets(packs,{"tacz","scope_acog_ta31"});
    auto& geo=loaded.model;
    for (auto name:{"ocular0","frustum_1","frustum_2","octagon12","bone7","red_illuminated"}) {
        int bone=geo.find(name); REQUIRE(bone>=0); CHECK(part(geo,bone)==Part::Body);
        CHECK(acogVisibility(geo.bones[bone],nullptr)==model::Visit::Draw);
    }
    CHECK(part(geo,geo.find("ocular"))==Part::Ocular);
    CHECK(part(geo,geo.find("ocular_ring"))==Part::Ring);
    CHECK(part(geo,geo.find("division2"))==Part::Hidden);
}
TEST_CASE("Scope scope_pos scope_view inverse matches independent attachment placement") {
    auto g=pack::parseJsonText(R"({"minecraft:geometry":[{"description":{"texture_width":16,"texture_height":16},"bones":[{"name":"root","pivot":[1,2,3],"rotation":[0,20,0]},{"name":"scope_pos","parent":"root","pivot":[2,4,5]}]}]})");
    auto a=pack::parseJsonText(R"({"minecraft:geometry":[{"description":{"texture_width":16,"texture_height":16},"bones":[{"name":"scope_view","pivot":[0,1.825,10]}]}]})");
    g["format_version"]="1.12.0"; a["format_version"]="1.12.0";
    auto gun=model::parseGeoModel(g),attachment=model::parseGeoModel(a);
    glm::mat4 path(1); for (int i:gun.path(gun.find("scope_pos"))) path*=model::partTransform(gun.bones[i]);
    auto result=aimInverse(gun,attachment)*glm::translate(glm::mat4(1),{0,-1.5f,0})*path
        *glm::translate(glm::mat4(1),{0,-1.5f,0})*model::partTransform(attachment.bones[0]);
    // Each positioning inverse maps its root-relative path to +1.5 before hand conjugation.
    for (int axis=0;axis<3;++axis) CHECK(result[3][axis]==doctest::Approx(0).epsilon(1e-5));
}
