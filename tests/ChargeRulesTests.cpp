#include <doctest/doctest.h>

#include <filesystem>
#include <limits>
#include "gun/ChargeRules.h"
#include "gun/SyncedShooterData.h"
#include "lua/ScriptApi.h"
#include "pack/GunPackLoader.h"
#include "pack/GunPackParser.h"

using namespace tacz;

TEST_CASE("Charge data is per fire mode and uses Java POJO defaults") {
    auto data = pack::parseGunData(pack::parseJsonText(R"({"charging":{"semi":{},"auto":{
        "type":"hold","increase_per_tick":0.1,"decrease_per_tick":0.2,"decrease_on_fire":0.8,
        "max_charge":2,"fire_threshold":1,"charge_during_cooldown":false},"burst":null}})"));
    REQUIRE(data.chargeDataFor(pack::FireMode::Semi));
    auto const& d = *data.chargeDataFor(pack::FireMode::Semi);
    CHECK(d.type == pack::ChargeType::Auto);
    CHECK(d.increasePerTick == .2f);
    CHECK(d.decreasePerTick == .5f);
    CHECK(d.decreaseOnFire == 0);
    CHECK(d.maxCharge == 1);
    CHECK(d.fireThreshold == .6f);
    CHECK(d.chargeDuringCooldown);
    auto hold = data.chargeDataFor(pack::FireMode::Auto);
    REQUIRE(hold);
    CHECK(hold->type == pack::ChargeType::Hold);
    CHECK(hold->increasePerTick == .1f);
    CHECK(hold->decreasePerTick == .2f);
    CHECK(hold->decreaseOnFire == .8f);
    CHECK(hold->maxCharge == 2);
    CHECK(hold->fireThreshold == 1);
    CHECK_FALSE(hold->chargeDuringCooldown);
    CHECK_FALSE(data.chargeDataFor(pack::FireMode::Burst));
    CHECK_FALSE(data.chargeDataFor(std::nullopt));
}

TEST_CASE("Charge AUTO requires maximum not HOLD threshold and early release decays") {
    pack::ChargeData d;
    d.increasePerTick = .25f;
    d.decreasePerTick = .125f;
    d.decreaseOnFire = 1;
    d.fireThreshold = .5f;
    gun::ChargeState s;
    s.input(true);
    s.tick(&d, true, true, false);
    s.tick(&d, true, true, false);
    CHECK(s.progress == .5f);
    CHECK(s.charging);
    CHECK_FALSE(s.ready);
    s.input(false);
    s.tick(&d, true, true, false);
    CHECK(s.progress == .375f);
    CHECK_FALSE(s.charging);
    CHECK_FALSE(s.ready);
    s.input(true);
    for (int i = 0; i < 3; ++i) s.tick(&d, true, true, false);
    CHECK(s.progress == 1);
    REQUIRE(s.ready);
    auto sequence = s.readySequence;
    CHECK(s.accepts(sequence));
    CHECK_FALSE(s.accepts(sequence - 1));
    s.fired(d);
    CHECK(s.firedProgress == 1);
    CHECK(s.progress == 0);
    CHECK_FALSE(s.accepts(sequence));
    for (int i = 0; i < 10; ++i) s.tick(&d, true, true, false);
    CHECK_FALSE(s.ready); // SEMI consumes held press only on success
    CHECK(s.progress == 0);
    s.input(false); s.input(true);
    for (int i = 0; i < 4; ++i) s.tick(&d, true, true, false);
    CHECK(s.ready);
    CHECK(s.readySequence > sequence);
}

TEST_CASE("Charge HOLD shoots at release threshold inclusive and keeps residual Java behavior") {
    pack::ChargeData d;
    d.type = pack::ChargeType::Hold;
    d.increasePerTick = .25f;
    d.fireThreshold = .5f;
    d.decreasePerTick = .125f;
    d.decreaseOnFire = .25f;
    gun::ChargeState s;
    s.input(true); s.tick(&d, true, true, false);
    s.input(false); s.tick(&d, true, true, false);
    CHECK_FALSE(s.ready);
    CHECK(s.progress == .125f);
    s.clear(); s.input(true);
    for (int i = 0; i < 2; ++i) s.tick(&d, true, true, false);
    CHECK_FALSE(s.ready);
    s.input(false); s.tick(&d, true, true, false);
    REQUIRE(s.ready);
    CHECK(s.progress == .5f);
    s.fired(d);
    CHECK(s.firedProgress == .5f);
    s.tick(&d, true, true, false);
    CHECK_FALSE(s.ready);
    CHECK(s.progress == .125f);
    s.clear(); s.input(true);
    for (int i = 0; i < 4; ++i) s.tick(&d, true, true, false);
    s.input(false); s.tick(&d, true, true, false); s.fired(d);
    s.tick(&d, true, true, false);
    CHECK(s.ready); // Java intentionally refires residual HOLD charge >= threshold
}

TEST_CASE("Charge DELAY keeps charging after release and always resets on fire") {
    pack::ChargeData d;
    d.type = pack::ChargeType::Delay;
    d.increasePerTick = .25f;
    gun::ChargeState s;
    s.input(true); s.tick(&d, true, true, false);
    s.input(false);
    for (int i = 0; i < 3; ++i) s.tick(&d, true, true, false);
    REQUIRE(s.ready);
    CHECK(s.charging);
    s.fired(d);
    CHECK(s.progress == 0);
    s.tick(&d, true, true, false);
    CHECK_FALSE(s.ready);
    CHECK_FALSE(s.charging);
}

TEST_CASE("Charge cooldown policy and AUTO continuous carry follow Java") {
    pack::ChargeData d;
    d.increasePerTick = .25f;
    gun::ChargeState s;
    s.input(true);
    for (int i = 0; i < 4; ++i) s.tick(&d, true, false, true);
    CHECK(s.progress == 1);
    CHECK_FALSE(s.ready);
    s.tick(&d, true, true, true);
    REQUIRE(s.ready);
    s.fired(d);
    CHECK(s.progress == 1); // decrease_on_fire defaults zero
    s.tick(&d, true, true, true);
    CHECK(s.ready);
    d.chargeDuringCooldown = false;
    s.clear(); s.input(true);
    s.tick(&d, true, false, true);
    CHECK(s.progress == 0);
    s.tick(&d, true, true, true);
    CHECK(s.progress == .25f);
}

TEST_CASE("Charge blocked actions decay without granting shots and lifecycle clear invalidates grants") {
    for (auto type : {pack::ChargeType::Auto, pack::ChargeType::Hold, pack::ChargeType::Delay}) {
        pack::ChargeData d;
        d.type = type; d.increasePerTick = .25f; d.decreasePerTick = .125f;
        gun::ChargeState s;
        s.input(true);
        for (int i = 0; i < 4; ++i) s.tick(&d, true, true, false);
        s.input(false);
        s.tick(&d, false, true, false); // reload/draw/bolt/no ammo: never an accepted release
        CHECK_FALSE(s.ready);
        auto sequence = s.readySequence;
        s.clear(); // reload accepted, switch, death, dimension, menu, exit
        CHECK(s.progress == 0);
        CHECK(s.firedProgress == 0);
        CHECK_FALSE(s.held);
        CHECK_FALSE(s.charging);
        CHECK_FALSE(s.accepts(sequence));
        s.input(true);
        for (int i = 0; i < 4; ++i) s.tick(&d, true, true, false);
        s.input(false); s.tick(&d, true, true, false);
        if (s.ready) CHECK(s.readySequence > sequence);
    }
}

TEST_CASE("Charge invalid data fails closed with no nonfinite synchronized amounts") {
    pack::ChargeData d;
    gun::ChargeState s;
    for (float bad : {-1.f, std::numeric_limits<float>::infinity(), std::numeric_limits<float>::quiet_NaN()}) {
        d.increasePerTick = bad; s.input(true); s.tick(&d, true, true, true);
        CHECK(s.progress == 0);
        CHECK_FALSE(s.ready);
    }
    d = {}; d.type.reset(); s.tick(&d, true, true, true);
    CHECK_FALSE(s.ready);
}

TEST_CASE("Charge sync roundtrip scopes grants and world replacement clears them") {
    gun::sync::Snapshot state;
    state.set({gun::sync::Key::ChargeProgress, .75f});
    state.set({gun::sync::Key::IsCharging, true});
    state.set({gun::sync::Key::ChargeReady, true});
    state.set({gun::sync::Key::ChargeSequence, int64_t{12}});
    state.set({gun::sync::Key::ChargeScope, int64_t{3}});
    auto decoded = gun::sync::decode(gun::sync::encode(gun::sync::full(42, state)));
    REQUIRE(decoded);
    gun::sync::EntityStore store; store.begin(1);
    REQUIRE(store.apply(1, decoded.message));
    CHECK(store.local(1, 42).chargeProgress() == .75f);
    CHECK(store.local(1, 42).isCharging());
    CHECK(store.local(1, 42).chargeReady());
    CHECK(store.local(1, 42).chargeSequence() == 12);
    CHECK(store.local(1, 42).chargeScope() == 3);
    store.begin(2);
    CHECK_FALSE(store.apply(1, decoded.message));
    CHECK_FALSE(store.local(2, 42).chargeReady());
    CHECK(store.local(2, 42).chargeProgress() == 0);
}

TEST_CASE("Charge script API exposes last accepted charge in current fire mode") {
    pack::GunData d;
    d.charging[pack::FireMode::Semi] = {};
    lua::ScriptApi api;
    api.data = &d; api.fireMode = pack::FireMode::Semi; api.chargeProgress = .75f;
    CHECK(api.hasChargeData());
    CHECK(api.getMaxCharge() == 1);
    CHECK(api.getFireThreshold() == .6f);
    CHECK(api.getChargeProgress() == .75f);
    CHECK(api.getChargeRatio() == .75f);
    api.chargeProgress = 2; CHECK(api.getChargeRatio() == 1);
    api.fireMode = pack::FireMode::Auto;
    CHECK_FALSE(api.hasChargeData());
    CHECK(api.getMaxCharge() == 0);
    CHECK(api.getFireThreshold() == 0);
    CHECK(api.getChargeRatio() == 0);
}

TEST_CASE("Charge reference revolvers parse their actual per-mode configuration") {
    std::vector<std::unique_ptr<pack::PackSource>> sources;
    sources.push_back(pack::openFolderPack(std::filesystem::u8path(TACZ_DEFAULT_PACK_DIR)));
    pack::GunPackRegistry registry;
    registry.load(std::move(sources), [](auto const&) {}, [](auto const&) {});
    for (auto name : {"rhino357", "taurus500", "taurus943"}) {
        auto entry = registry.gun({"tacz", name});
        REQUIRE(entry);
        auto charge = entry->data.chargeDataFor(pack::FireMode::Semi);
        REQUIRE(charge);
        REQUIRE(gun::ChargeState::valid(*charge));
        gun::ChargeState state; state.input(true);
        int ticks = 0;
        while (!state.ready && ticks++ < 100) state.tick(charge, true, true, false);
        CHECK(state.ready);
        CHECK(state.progress == charge->maxCharge);
    }
}
