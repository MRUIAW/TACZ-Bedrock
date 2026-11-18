#pragma once

#include <array>
#include <cstdint>
#include <string>

// Counters and report text of the third-person render probe. Pure data: nothing here touches
// the game. The hook feeds one Sample per DataDrivenRenderer::render call; the probe only
// observes and never changes what is drawn.
namespace tacz::model::actorprobe {

// What one render call saw about the actor and its held item.
struct Sample {
    bool hasActor = false;
    bool isPlayer = false;
    bool isLocal = false;       // the actor is the local player
    bool hasItemStack = false;  // ActorRenderData::mItemStack was set
    bool itemIsGun = false;     // mItemStack (or the player's selected item) is a TACZ gun
    bool selectedIsGun = false; // the player's selected item is a TACZ gun
    bool firstPerson = false;   // the local camera is first person (perspective 0)
    bool inUi = false;          // ActorRenderData::mIsInUI
    bool nested = false;        // this call happened inside another probed render call
    bool sameThreadAsHand = true;
};

struct Counts {
    uint64_t calls = 0, noActor = 0;
    uint64_t players = 0, local = 0, remote = 0;
    uint64_t withItemStack = 0, itemGun = 0, selectedGun = 0;
    uint64_t localThirdPerson = 0, localFirstPerson = 0, localThirdPersonGun = 0, remoteGun = 0;
    uint64_t inUi = 0, nested = 0, otherThread = 0;
};

inline void add(Counts& c, Sample const& s) {
    ++c.calls;
    if (!s.hasActor) { ++c.noActor; return; }
    if (s.inUi) ++c.inUi;
    if (s.nested) ++c.nested;
    if (!s.sameThreadAsHand) ++c.otherThread;
    if (!s.isPlayer) return;
    ++c.players;
    if (s.hasItemStack) ++c.withItemStack;
    if (s.itemIsGun) ++c.itemGun;
    if (s.selectedIsGun) ++c.selectedGun;
    if (s.isLocal) {
        ++c.local;
        if (s.firstPerson) ++c.localFirstPerson;
        else {
            ++c.localThirdPerson;
            if (s.selectedIsGun) ++c.localThirdPersonGun;
        }
    } else {
        ++c.remote;
        if (s.selectedIsGun) ++c.remoteGun;
    }
}

// The probe answers "does the third-person path run through this renderer, and can the held gun be
// read there". verdictLocal/verdictRemote name the finding in one word for the log.
inline char const* verdictLocal(Counts const& c) {
    if (!c.calls) return "no-calls";
    if (!c.local) return "local-player-not-seen";
    if (!c.localThirdPerson) return "local-first-person-only";
    return c.localThirdPersonGun ? "local-third-person-gun-seen" : "local-third-person-no-gun";
}
inline char const* verdictRemote(Counts const& c) {
    if (!c.calls) return "no-calls";
    if (!c.remote) return "no-remote-player";
    return c.remoteGun ? "remote-gun-seen" : "remote-no-gun";
}

// Report at most once per interval and only when something changed since the last line.
struct Throttle {
    int64_t lastMs = -1;
    uint64_t lastCalls = 0;
    bool due(int64_t nowMs, uint64_t calls, int64_t intervalMs) {
        if (calls == lastCalls) return false;
        if (lastMs >= 0 && nowMs - lastMs < intervalMs) return false;
        lastMs = nowMs; lastCalls = calls;
        return true;
    }
};

} // namespace tacz::model::actorprobe
