#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "pack/ChargeData.h"

namespace tacz::gun {

// LocalPlayerShoot.chargeShoot, advanced ONLY by the server's existing tick.
// readySequence grants one trigger request; a stale/duplicate ShootPacket cannot
// reuse it. Last fired charge stays separate for ModernKineticGunScriptAPI.
struct ChargeState {
    float progress = 0;
    float firedProgress = 0;
    bool charging = false;
    bool held = false;
    bool succeeded = false;
    bool ready = false;
    int64_t readySequence = 0;

    void clear() {
        auto sequence = readySequence; // never reuse a grant after switching
        *this = {};
        readySequence = sequence;
    }
    void input(bool value) {
        held = value;
        if (!value) succeeded = false;
    }
    static bool valid(pack::ChargeData const& d) {
        return d.type && std::isfinite(d.increasePerTick) && d.increasePerTick >= 0
            && std::isfinite(d.decreasePerTick) && d.decreasePerTick >= 0
            && std::isfinite(d.decreaseOnFire) && d.decreaseOnFire >= 0
            && std::isfinite(d.maxCharge) && d.maxCharge > 0
            && std::isfinite(d.fireThreshold) && d.fireThreshold >= 0;
    }
    void tick(pack::ChargeData const* d, bool canCharge, bool cooldownReady, bool continuous) {
        if (!d || !valid(*d)) { clear(); return; }
        bool duringCooldown = d->chargeDuringCooldown || cooldownReady;
        bool shouldCharge = held && (continuous || !succeeded);
        bool allowed = canCharge && duringCooldown;
        bool advancing = allowed && (shouldCharge || (*d->type == pack::ChargeType::Delay && progress > 0));
        bool request = false;
        if (advancing) {
            charging = true;
            progress = std::min(progress + d->increasePerTick, d->maxCharge);
            request = *d->type != pack::ChargeType::Hold && progress >= d->maxCharge;
        } else {
            // Java HOLD keeps its progress while requesting a release shot.
            request = *d->type == pack::ChargeType::Hold && duringCooldown && progress >= d->fireThreshold;
            if (!request) {
                charging = false;
                progress = std::max(progress - d->decreasePerTick, 0.f);
            }
        }
        request = request && canCharge && cooldownReady && (continuous || !succeeded);
        if (request && !ready) ++readySequence;
        ready = request;
    }
    bool accepts(int64_t sequence) const { return ready && sequence == readySequence; }
    void fired(pack::ChargeData const& d) {
        firedProgress = progress;
        progress = d.type == pack::ChargeType::Delay ? 0.f : std::max(progress - d.decreaseOnFire, 0.f);
        ready = false;
        succeeded = held; // HOLD release does not consume the next press
    }
};

} // namespace tacz::gun
