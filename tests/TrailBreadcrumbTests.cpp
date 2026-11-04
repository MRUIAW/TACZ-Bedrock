#include <doctest/doctest.h>
#include <algorithm>
#include <fstream>
#include "model/CampfireTrail.h"
#include "model/TrailBreadcrumb.h"
#include "client/render/TrailBreadcrumb.h"

namespace c=tacz::model::campfiretrail;
namespace b=tacz::model::trailbreadcrumb;
TEST_CASE("resource preflight clears successful and partial reads at each native boundary") {
    std::string bytes="stale previous read";
    unsigned calls=0;
    auto json=[&](std::string& output) { ++calls; REQUIRE(output.empty()); output="{\"particle_effect\":{}}"; return true; };
    auto texture=[&](std::string& output) { ++calls; REQUIRE(output.empty()); output.assign("\x89PNG\r\n",6); return true; };
    REQUIRE(c::readResource(bytes,json)); CHECK(bytes=="{\"particle_effect\":{}}");
    REQUIRE(c::readResource(bytes,texture)); CHECK(bytes.size()==6); CHECK(calls==2);
    CHECK_FALSE(c::readResource(bytes,[&](std::string& output) { REQUIRE(output.empty()); output="partial"; return false; }));
    REQUIRE(c::readResource(bytes,texture)); CHECK(bytes.size()==6); CHECK(calls==3);
    CHECK_FALSE(c::readResource(bytes,[](std::string& output) { REQUIRE(output.empty()); return false; }));
    CHECK(bytes.empty());
}
TEST_CASE("breadcrumb process window bounds submissions routes and duplicate asynchronous observations") {
    b::Window w;
    for (unsigned i=1;i<=12;++i) { CHECK(w.route()==i); CHECK(w.captureAttempt()==i); }
    for (unsigned i=0;i<100;++i) { CHECK(w.route()==0); CHECK(w.captureAttempt()==0); }
    for (unsigned i=1;i<=12;++i) { CHECK(w.submit()==i); w.bind(i,1000+i); }
    CHECK(w.submit()==0); w.bind(13,99999); w.bind(0,99999);
    CHECK(w.claim(0,b::Phase::Capture)==0); CHECK(w.claim(99999,b::Phase::Capture)==0);
    CHECK(w.claim(1001,b::Phase::Capture)==1); CHECK(w.claim(1001,b::Phase::Capture)==0);
    CHECK(w.claim(1001,b::Phase::Observed)==1); CHECK(w.claim(1001,b::Phase::Observed)==0);
    CHECK(w.claim(1012,b::Phase::Observed)==12); CHECK(w.claim(1012,b::Phase::Capture)==12);
    c::Budget budget; CHECK_FALSE(budget.pending());
    auto token=budget.reserve(1,50,100); REQUIRE(token); CHECK(budget.pending());
    CHECK(budget.acknowledge(token)); CHECK_FALSE(budget.pending());
    REQUIRE(budget.reserve(1,50,100)); budget.settlePending(); CHECK_FALSE(budget.pending());
    REQUIRE(budget.reserveNative(1,50,100)); CHECK_FALSE(budget.pending());
    auto first=budget.reserve(1,50,100),second=budget.reserve(1,50,100);
    REQUIRE(first); REQUIRE(second); CHECK(budget.pending());
    budget.cancelBeforeDispatch(first); CHECK(budget.pending());
    CHECK_FALSE(budget.advance(21,1049)); CHECK(budget.pending());
    CHECK(budget.advance(21,1050)); CHECK_FALSE(budget.pending());
    CHECK_FALSE(budget.acknowledge(second));
}
TEST_CASE("production breadcrumb writer makes complete bounded records immediately readable without closing") {
    namespace d=tacz::client::trailbreadcrumb;
    auto dir=std::filesystem::path(TACZ_PROJECT_DIR)/"build/trail-breadcrumb-test";
    REQUIRE(d::initialize(dir));
    d::write(0,"must-not-write");
    for (unsigned i=1;i<=12;++i) {
        auto sample=d::submit(); REQUIRE(sample==i); d::bind(sample,500+i);
        d::write(sample,"test.before",500+i,"detail=line1\nline2");
        d::write(sample,"test.after",500+i);
    }
    CHECK(d::submit()==0); d::write(d::submit(),"must-not-write");
    std::ifstream file(dir/"campfire-trail-breadcrumb.log",std::ios::binary); REQUIRE(file.good());
    std::string text{std::istreambuf_iterator<char>(file),{}};
    auto session=text.rfind("stage=session.begin"); REQUIRE(session!=std::string::npos);
    auto tail=text.substr(session);
    CHECK(tail.find("must-not-write")==std::string::npos);
    CHECK(tail.find("sample=12 token=512 stage=test.after")!=std::string::npos);
    CHECK(tail.find("detail=line1 line2\r\n")!=std::string::npos);
    CHECK(std::count(tail.begin(),tail.end(),'\n')==25); // session + 24 flushed records
    CHECK(tail.ends_with("stage=test.after\r\n"));
}
