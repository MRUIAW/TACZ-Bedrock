#include <ostream>
#include <doctest/doctest.h>
#include "gun/CrawlIntent.h"
#include "gun/CrawlObservability.h"
#include <string_view>
namespace c=tacz::gun::crawlintent;
TEST_CASE("crawl intent enters and rewrites every tick") {
    c::State s; c::Checks checks;
    CHECK(std::string_view(s.accept(true,1,100))=="none");
    CHECK(s.step(checks,false,false)==c::Write::Set);
    CHECK(s.ownedIntent);
    CHECK(s.step(checks,true,false)==c::Write::Set);
    CHECK(s.step(checks,false,false)==c::Write::Set);
    CHECK(std::string_view(s.accept(false,2,101))=="none");
    CHECK(s.step(checks,true,false)==c::Write::Clear);
    CHECK(s.step(checks,false,false)==c::Write::None);
}
TEST_CASE("crawl intent rejects sequence replay and reordering") {
    c::State s;
    CHECK(std::string_view(s.accept(true,0,0))=="sequence");
    CHECK(std::string_view(s.accept(true,5,0))=="none");
    CHECK(std::string_view(s.accept(false,4,0))=="sequence");
    CHECK(std::string_view(s.accept(false,5,0))=="sequence");
    CHECK(s.desired);
    CHECK(std::string_view(s.accept(false,6,0))=="none");
    CHECK_FALSE(s.desired);
}
TEST_CASE("crawl intent ten tick cooldown never delays exit") {
    c::State s;
    s.accept(true,1,10); s.accept(false,2,10);
    CHECK(std::string_view(s.accept(true,3,19))=="cooldown");
    CHECK_FALSE(s.desired);
    CHECK(std::string_view(s.accept(true,4,20))=="none");
    CHECK(std::string_view(s.accept(false,5,20))=="none");
    CHECK(std::string_view(s.accept(true,6,19))=="cooldown");
}
TEST_CASE("crawl intent leaves native low ceiling crawl untouched") {
    c::State s; c::Checks checks;
    s.accept(true,1,10);
    CHECK(s.step(checks,true,true)==c::Write::None);
    CHECK_FALSE(s.ownedIntent);
    s.accept(false,2,11);
    CHECK(s.step(checks,true,true)==c::Write::None);
    s.accept(true,3,20);
    CHECK(s.step(checks,false,false)==c::Write::Set);
    CHECK(s.step(checks,true,true)==c::Write::None);
    CHECK_FALSE(s.ownedIntent);
    s.accept(false,4,21);
    CHECK(s.step(checks,true,false)==c::Write::None);
}
TEST_CASE("crawl intent each failed Java check clears only owned state") {
    for (int i=0;i<10;++i) {
        c::State s; c::Checks checks; s.accept(true,1,10); s.step(checks,false,false);
        switch(i) {
        case 0: checks.alive=false; break; case 1: checks.spectator=true; break;
        case 2: checks.riding=true; break; case 3: checks.swimming=true; break;
        case 4: checks.grounded=false; break; case 5: checks.sleeping=true; break;
        case 6: checks.gliding=true; break; case 7: checks.jumping=true; break;
        case 8: checks.gunAllowed=false; break; case 9: checks.enabled=false; break;
        }
        CHECK_FALSE(checks.allowed());
        CHECK(s.step(checks,true,false)==c::Write::Clear);
        CHECK_FALSE(s.desired); CHECK_FALSE(s.ownedIntent);
        CHECK(s.step(checks,true,false)==c::Write::None);
    }
}
TEST_CASE("crawl intent offline dimension and disable discard desired") {
    for (int i=0;i<3;++i) {
        c::State s; c::Checks checks; s.accept(true,1,1); s.step(checks,false,false);
        if (i==0) checks.online=false;
        if (i==1) checks.sameScope=false;
        if (i==2) checks.enabled=false;
        CHECK(s.step(checks,true,false)==c::Write::Clear);
        CHECK_FALSE(s.desired);
        CHECK(s.sequence==1);
        checks={}; CHECK(s.step(checks,false,false)==c::Write::None);
    }
}
TEST_CASE("crawl input toggle keeps on release and exits on next press") {
    c::Input s;
    CHECK(s.key(true,true,0)); CHECK(s.desired);
    CHECK_FALSE(s.key(true,true,1));
    CHECK_FALSE(s.key(false,true,1)); CHECK(s.desired);
    CHECK(s.key(true,true,2)); CHECK_FALSE(s.desired);
    s.key(false,true,3);
    CHECK_FALSE(s.key(true,true,9));
    s.key(false,true,9);
    CHECK(s.key(true,true,10));
    CHECK(s.key(false,false,10)); CHECK_FALSE(s.desired);
}
TEST_CASE("crawl input hold releases immediately with cooldown") {
    c::Input s; s.hold=true;
    CHECK(s.key(true,true,0));
    CHECK(s.key(false,true,1)); CHECK_FALSE(s.desired);
    CHECK_FALSE(s.key(true,true,2));
    CHECK(s.key(true,true,10));
    s.clear(); CHECK_FALSE(s.desired); CHECK_FALSE(s.down);
}
TEST_CASE("crawl intent detailed and heartbeat budgets are bounded independently") {
    tacz::gun::crawltrial::diagnostics::IntentLogBudget budget;
    for (uint64_t i=0;i<2048;++i) CHECK(budget.take(i*50));
    CHECK_FALSE(budget.take(200000));
    for (uint64_t i=0;i<45;++i) CHECK(budget.take(200000+i*2000,true));
    CHECK_FALSE(budget.take(400000,true));
    CHECK(budget.finish()); CHECK_FALSE(budget.finish()); CHECK_FALSE(budget.take(500000));
    budget={};
    for (int i=0;i<64;++i) CHECK(budget.take(1));
    CHECK_FALSE(budget.take(1)); CHECK(budget.take(1000));
}
