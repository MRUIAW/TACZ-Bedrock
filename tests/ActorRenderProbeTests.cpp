#include <doctest/doctest.h>

#include <string>

#include "model/ActorRenderProbe.h"

using namespace tacz::model::actorprobe;

namespace {
Sample player(bool local, bool firstPerson, bool gun) {
    Sample s;
    s.hasActor = true; s.isPlayer = true; s.isLocal = local; s.firstPerson = firstPerson;
    s.hasItemStack = true; s.itemIsGun = gun; s.selectedIsGun = gun;
    return s;
}
}

TEST_CASE("Actor render probe: calls without an actor or a player only count the call") {
    Counts c;
    add(c, Sample{});
    Sample mob; mob.hasActor = true;
    add(c, mob);
    CHECK(c.calls == 2);
    CHECK(c.noActor == 1);
    CHECK(c.players == 0);
    CHECK(std::string(verdictLocal(c)) == "local-player-not-seen");
    CHECK(std::string(verdictRemote(c)) == "no-remote-player");
}

TEST_CASE("Actor render probe: local player is split by camera perspective") {
    Counts c;
    add(c, player(true, true, true));
    CHECK(c.localFirstPerson == 1);
    CHECK(c.localThirdPerson == 0);
    CHECK(std::string(verdictLocal(c)) == "local-first-person-only");
    add(c, player(true, false, false));
    CHECK(std::string(verdictLocal(c)) == "local-third-person-no-gun");
    add(c, player(true, false, true));
    CHECK(c.localThirdPersonGun == 1);
    CHECK(std::string(verdictLocal(c)) == "local-third-person-gun-seen");
    CHECK(c.local == 3);
}

TEST_CASE("Actor render probe: remote players and their guns") {
    Counts c;
    add(c, player(false, false, false));
    CHECK(std::string(verdictRemote(c)) == "remote-no-gun");
    add(c, player(false, false, true));
    CHECK(c.remote == 2);
    CHECK(c.remoteGun == 1);
    CHECK(c.itemGun == 1);
    CHECK(c.selectedGun == 1);
    CHECK(std::string(verdictRemote(c)) == "remote-gun-seen");
}

TEST_CASE("Actor render probe: ui, nested and other-thread calls are counted") {
    Counts c;
    Sample s = player(false, false, false);
    s.inUi = true; s.nested = true; s.sameThreadAsHand = false;
    add(c, s);
    CHECK(c.inUi == 1);
    CHECK(c.nested == 1);
    CHECK(c.otherThread == 1);
    CHECK(std::string(verdictLocal(Counts{})) == "no-calls");
    CHECK(std::string(verdictRemote(Counts{})) == "no-calls");
}

TEST_CASE("Actor render probe: report throttle is quiet without news and rate limited") {
    Throttle t;
    CHECK_FALSE(t.due(0, 0, 2000));
    CHECK(t.due(100, 5, 2000));
    CHECK_FALSE(t.due(150, 5, 2000));  // nothing new
    CHECK_FALSE(t.due(1000, 9, 2000)); // new calls, inside the interval
    CHECK(t.due(2100, 9, 2000));
    CHECK_FALSE(t.due(9000, 9, 2000));
}
