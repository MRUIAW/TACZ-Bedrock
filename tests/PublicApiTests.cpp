#include <doctest/doctest.h>
#include <ostream>

#include "nbt/GunItem.h"
#include "tacz/api/DefaultAssets.h"
#include "tacz/api/LogicalSide.h"
#include "tacz/api/Macro.h"
#include "tacz/api/ResourceLocation.h"
#include "tacz/api/TimelessAPI.h"
#include "tacz/api/client/animation/AnimationController.h"
#include "tacz/api/client/animation/AnimationListener.h"
#include "tacz/api/client/animation/gltf/GltfAnimationData.h"
#include "tacz/api/client/animation/interpolator/Interpolator.h"
#include "tacz/api/client/animation/interpolator/Interpolators.h"
#include "tacz/api/client/animation/statemachine/AnimationStateMachine.h"
#include "tacz/api/client/gameplay/IClientPlayerGunOperator.h"
#include "tacz/api/client/other/IThirdPersonAnimation.h"
#include "tacz/api/client/other/KeepingItemRenderer.h"
#include "tacz/api/client/other/ThirdPersonManager.h"
#include "tacz/api/entity/IGunOperator.h"
#include "tacz/api/entity/ITargetEntity.h"
#include "tacz/api/entity/KnockBackModifier.h"
#include "tacz/api/entity/ReloadState.h"
#include "tacz/api/entity/ShootResult.h"
#include "tacz/api/event/common/GunDamageSourcePart.h"
#include "tacz/api/event/common/KubeJSGunEventPoster.h"
#include "tacz/api/item/FireMode.h"
#include "tacz/api/item/GunTabType.h"
#include "tacz/api/item/IAmmo.h"
#include "tacz/api/item/IAmmoBox.h"
#include "tacz/api/item/IAttachment.h"
#include "tacz/api/item/IBlock.h"
#include "tacz/api/item/IGun.h"
#include "tacz/api/item/attachment/AttachmentType.h"
#include "tacz/api/item/builder/AmmoBoxItemBuilder.h"
#include "tacz/api/item/builder/AmmoItemBuilder.h"
#include "tacz/api/item/builder/AttachmentItemBuilder.h"
#include "tacz/api/item/builder/BlockItemBuilder.h"
#include "tacz/api/item/builder/GunItemBuilder.h"
#include "tacz/api/item/gun/AbstractGunItem.h"
#include "tacz/api/item/gun/GunItemManager.h"
#include "tacz/api/item/nbt/AmmoBoxItemDataAccessor.h"
#include "tacz/api/item/nbt/AmmoItemDataAccessor.h"
#include "tacz/api/item/nbt/AttachmentItemDataAccessor.h"
#include "tacz/api/item/nbt/BlockItemDataAccessor.h"
#include "tacz/api/item/nbt/GunItemDataAccessor.h"
#include "tacz/api/item/nbt/ItemDataAccessor.h"
#include "tacz/api/GunProperties.h"
#include "tacz/api/modifier/AttachmentPropertyManager.h"
#include "tacz/api/modifier/CacheValue.h"
#include "tacz/api/modifier/IAttachmentModifier.h"
#include "tacz/api/modifier/JsonProperty.h"
#include "tacz/api/modifier/Modifier.h"
#include "tacz/api/modifier/ParameterizedCache.h"
#include "tacz/api/modifier/ParameterizedCachePair.h"
#include "tacz/api/resource/ResourceManager.h"

TEST_CASE("Public API ResourceLocation parsing and defaults") {
    using tacz::api::DefaultAssets;
    using tacz::api::ResourceLocation;

    auto id = ResourceLocation::parse("tacz:ak47");
    REQUIRE(id.has_value());
    CHECK(id->getNamespace() == "tacz");
    CHECK(id->getPath() == "ak47");
    CHECK(id->toString() == "tacz:ak47");
    CHECK(*id == DefaultAssets::defaultGunId());

    auto defNs = ResourceLocation::parse("stone");
    REQUIRE(defNs.has_value());
    CHECK(defNs->getNamespace() == "minecraft");
    CHECK(defNs->getPath() == "stone");

    CHECK_FALSE(ResourceLocation::parse("BAD:CAPS").has_value());
    CHECK_FALSE(ResourceLocation::parse(":missing").has_value());
    CHECK(DefaultAssets::isEmptyGunId(DefaultAssets::emptyGunId()));
    CHECK_FALSE(DefaultAssets::isEmptyGunId(DefaultAssets::defaultGunId()));
}

TEST_CASE("Public API ReloadState matches Java semantics") {
    using tacz::api::entity::ReloadState;

    ReloadState idle;
    CHECK(idle.getStateType() == ReloadState::StateType::NOT_RELOADING);
    CHECK(idle.getCountDown() == ReloadState::NOT_RELOADING_COUNTDOWN);
    CHECK_FALSE(idle.isReloading());

    ReloadState emptyFeed(ReloadState::StateType::EMPTY_RELOAD_FEEDING, 1200);
    CHECK(emptyFeed.isReloading());
    CHECK(emptyFeed.isReloadingEmpty());
    CHECK_FALSE(emptyFeed.isReloadingTactical());
    CHECK_FALSE(emptyFeed.isReloadFinishing());
    CHECK(emptyFeed.getCountDown() == 1200);

    ReloadState tacFinish(ReloadState::StateType::TACTICAL_RELOAD_FINISHING, 350);
    CHECK(tacFinish.isReloading());
    CHECK(tacFinish.isReloadingTactical());
    CHECK(tacFinish.isReloadFinishing());
    CHECK(tacFinish.getCountDown() == 350);

    using State = ReloadState::StateType;
    ReloadState idleWithStoredCountDown(State::NOT_RELOADING, 1200);
    CHECK(idleWithStoredCountDown.getCountDown() == idle.getCountDown());
    CHECK(idleWithStoredCountDown != idle);
    CHECK(idleWithStoredCountDown == ReloadState(State::NOT_RELOADING, 1200));
    CHECK(idleWithStoredCountDown != emptyFeed);
}

TEST_CASE("Public API FireMode and AttachmentType conversions") {
    using namespace tacz::api::item;

    CHECK(fireModeFromName("AUTO") == FireMode::AUTO);
    CHECK(fireModeFromName("auto") == FireMode::AUTO);
    CHECK(fireModeFromName("AuTo") == FireMode::AUTO);
    CHECK(fireModeFromName("semi") == FireMode::SEMI);
    CHECK(fireModeFromName("BURST") == FireMode::BURST);
    CHECK(fireModeFromName("nope") == FireMode::UNKNOWN);
    CHECK(fireModeToName(FireMode::AUTO) == "AUTO");

    CHECK(attachmentTypeFromName("scope") == AttachmentType::SCOPE);
    CHECK(attachmentTypeFromName("EXTENDED_MAG") == AttachmentType::EXTENDED_MAG);
    CHECK(attachmentTypeFromName("invalid") == AttachmentType::NONE);
    CHECK(attachmentTypeToName(AttachmentType::MUZZLE) == "muzzle");
    CHECK(attachment::attachmentTypeToTagSuffix(AttachmentType::GRIP) == "GRIP");
}

TEST_CASE("GunFireMode NBT parser accepts ASCII casing") {
    using tacz::nbt::parseFireModeName;
    using tacz::pack::FireMode;

    CHECK(parseFireModeName("AUTO") == FireMode::Auto);
    CHECK(parseFireModeName("auto") == FireMode::Auto);
    CHECK(parseFireModeName("AuTo") == FireMode::Auto);
    CHECK(parseFireModeName("sEmI") == FireMode::Semi);
    CHECK(parseFireModeName("bUrSt") == FireMode::Burst);
    CHECK_FALSE(parseFireModeName("Unknown").has_value());
    CHECK_FALSE(parseFireModeName("").has_value());
    CHECK_FALSE(parseFireModeName("auto ").has_value());
}

TEST_CASE("Public API NBT tag constants and IGunOperator null handle") {
    using namespace tacz::api::item::nbt;

    CHECK(GunItemDataAccessor::GUN_ID_TAG == "GunId");
    CHECK(GunItemDataAccessor::GUN_CURRENT_AMMO_COUNT_TAG == "GunCurrentAmmoCount");
    CHECK(AmmoItemDataAccessor::AMMO_ID_TAG == "AmmoId");
    CHECK(AttachmentItemDataAccessor::ATTACHMENT_ID_TAG == "AttachmentId");
    CHECK(AmmoBoxItemDataAccessor::ALL_TYPE_CREATIVE_TAG == "AllTypeCreative");
    CHECK(BlockItemDataAccessor::BLOCK_ID == "BlockId");

    auto op = tacz::api::entity::IGunOperator::fromLivingEntity(nullptr);
    CHECK_FALSE(op.valid());
    CHECK(op.getActor() == nullptr);

    auto kb = tacz::api::entity::KnockBackModifier::fromLivingEntity(nullptr);
    CHECK_FALSE(kb.valid());
    CHECK(kb.getActor() == nullptr);

    auto cliOp = tacz::api::client::gameplay::IClientPlayerGunOperator::fromLocalPlayer(nullptr);
    CHECK_FALSE(cliOp.valid());
    CHECK(cliOp.getPlayer() == nullptr);
}

TEST_CASE("Public API Phase 2 ShootResult, builders, and stubs") {
    using tacz::api::ResourceLocation;
    using tacz::api::entity::ShootResult;
    using tacz::api::item::FireMode;
    using tacz::api::item::AttachmentType;
    using namespace tacz::api::item::builder;
    using tacz::api::item::gun::GunItemManager;

    CHECK(static_cast<int32_t>(ShootResult::SUCCESS) == 0);
    CHECK(static_cast<int32_t>(ShootResult::OVERHEATED) == 15);

    // Fluent builder chaining compiles cleanly without requiring native ItemStack definition.
    auto gunBuilder = GunItemBuilder::create()
        .setId(ResourceLocation{"tacz", "ak47"})
        .setCount(1)
        .setAmmoCount(30)
        .setFireMode(FireMode::AUTO)
        .setAmmoInBarrel(true)
        .putAttachment(AttachmentType::SCOPE, ResourceLocation{"tacz", "scope_acog_ta31"})
        .setHeatData(false);
    (void)gunBuilder;

    auto ammoBuilder = AmmoItemBuilder::create()
        .setId(ResourceLocation{"tacz", "762x39"})
        .setCount(60);
    (void)ammoBuilder;

    auto attBuilder = AttachmentItemBuilder::create()
        .setId(ResourceLocation{"tacz", "scope_acog_ta31"})
        .setCount(1);
    (void)attBuilder;

    auto boxBuilder = AmmoBoxItemBuilder::create()
        .setAmmoId(ResourceLocation{"tacz", "762x39"})
        .setAmmoCount(120)
        .setAmmoLevel(1);
    (void)boxBuilder;

    auto blkBuilder = BlockItemBuilder::create()
        .setId(ResourceLocation{"tacz", "gun_smith_table"})
        .setCount(1);
    (void)blkBuilder;

    CHECK(GunItemManager::isRegisteredGunItemType("modern_kinetic"));
    CHECK_FALSE(GunItemManager::isRegisteredGunItemType("unknown_type"));
    CHECK(GunItemManager::getBedrockItemId("modern_kinetic") == "tacz:modern_kinetic_gun");
}

TEST_CASE("Public API Phase 3 modifiers and third-person types") {
    using namespace tacz::api::modifier;
    using namespace tacz::api::client::other;

    CacheValue<int> cv{42};
    CHECK(cv.getValue() == 42);
    cv.setValue(99);
    CHECK(cv.getValue() == 99);

    JsonProperty<double> jp{1.5};
    CHECK(jp.getValue() == doctest::Approx(1.5));
    CHECK(jp.getComponents().empty());

    std::vector<Modifier> mods{
        Modifier{2.0, 0.25, 1.0, {}},
        Modifier{0.0, 0.25, 0.5, {}},
    };
    auto cache = ParameterizedCache<double>::of(mods, 10.0);
    // (10 + 2) * (1 + 0.5) * 0.5 = 9.0
    CHECK(cache.evalArithmetic() == doctest::Approx(9.0));
    CHECK(cache.evalArithmetic(20.0) == doctest::Approx(16.5));

    auto pair = ParameterizedCachePair<float, float>::of(
        {Modifier{1.0, 0.0, 1.0, {}}},
        {Modifier{0.0, -0.5, 1.0, {}}},
        4.0f,
        8.0f
    );
    auto [l, r] = pair.evalArithmetic();
    CHECK(l == doctest::Approx(5.0f));
    CHECK(r == doctest::Approx(4.0f));

    ThirdPersonPoseContext poseCtx{};
    poseCtx.headPitchDeg = -10.0f;
    poseCtx.headYawDeg   = 15.0f;
    CHECK_FALSE(poseCtx.valid);

    // Java AttachmentPropertyManager built-in modifiers & utility evals.
    auto const modsList = AttachmentPropertyManager::getModifiers();
    REQUIRE(modsList.size() >= 17);
    std::vector<std::string> const expectedOrder{
        "ads", "ammo_speed", "armor_ignore", "damage", "effective_range",
        "explosion", "head_shot", "ignite", "inaccuracy", "knockback",
        "pierce", "recoil_push", "recoil", "rpm", "silence",
        "weight_modifier", "movement_speed"
    };
    int builtInDiagramSum = 0;
    for (size_t i = 0; i < expectedOrder.size(); ++i) {
        CHECK(modsList[i].first == expectedOrder[i]);
        REQUIRE(modsList[i].second != nullptr);
        CHECK(modsList[i].second->getId() == expectedOrder[i]);
        builtInDiagramSum += modsList[i].second->getDiagramsDataSize();
    }
    CHECK(builtInDiagramSum == 16);

    CHECK(AttachmentPropertyManager::eval(std::vector<bool>{true, true}, true) == true);
    CHECK(AttachmentPropertyManager::eval(std::vector<bool>{true, false}, true) == false);
    CHECK(AttachmentPropertyManager::eval(std::vector<bool>{false, true}, false) == true);
    CHECK(AttachmentPropertyManager::eval(std::vector<bool>{false, false}, false) == false);
    CHECK(AttachmentPropertyManager::functionEval(10.0, 5.0, "y = x * 2 + r") == doctest::Approx(25.0));
    CHECK(AttachmentPropertyManager::functionEval(10.0, 5.0, "") == doctest::Approx(10.0));

    // GunProperties typed getCache / setCache and GunData helpers.
    AttachmentCacheProperty prop;
    prop.setCache(tacz::api::GunProperties::ROUNDS_PER_MINUTE, 750);
    CHECK(prop.rpm == 750);
    CHECK(prop.getCache(tacz::api::GunProperties::ROUNDS_PER_MINUTE) == 750);
    REQUIRE(prop.getCache<int>("rpm") != nullptr);
    CHECK(*prop.getCache<int>("rpm") == 750);
    prop.setCache<int>("custom_test", 123);
    REQUIRE(prop.getCache<int>("custom_test") != nullptr);
    CHECK(*prop.getCache<int>("custom_test") == 123);

    tacz::api::resource::GunData gd;
    gd.roundsPerMinute = 600;
    gd.fireModeAdjust[tacz::api::item::FireMode::SEMI].roundsPerMinute = -100;
    CHECK(gd.getRoundsPerMinute(tacz::api::item::FireMode::AUTO) == 600);
    CHECK(gd.getRoundsPerMinute(tacz::api::item::FireMode::SEMI) == 500);
    CHECK(gd.getInaccuracy(InaccuracyType::STAND) == doctest::Approx(5.0f));
    CHECK(gd.getInaccuracy(InaccuracyType::AIM, -1.0f) == doctest::Approx(0.0f));

    auto const ms = MoveSpeed::of(MoveSpeed{0.1f, -0.2f, 0.0f}, {MoveSpeed{0.05f, 0.1f, -0.5f}});
    CHECK(ms.baseMultiplier == doctest::Approx(0.15f));
    CHECK(ms.aimMultiplier == doctest::Approx(0.0f));
    CHECK(ms.reloadMultiplier == doctest::Approx(0.0f));

    // Exercise a built-in modifier's initCache / eval / getPropertyDiagramsData directly without Minecraft runtime.
    auto adsMod = AttachmentPropertyManager::getModifier("ads");
    REQUIRE(adsMod != nullptr);
    CHECK(adsMod->getOptionalFields() == "ads_addend");
    ItemStackBase const* dummyItem = nullptr;
    gd.aimTime = 0.25f;
    auto adsVal = adsMod->initCacheErased(*dummyItem, gd);
    adsMod->evalErased({R"({"ads":{"addend":-0.05}})"}, adsVal);
    prop.setAnyCache("ads", adsVal);
    CHECK(prop.ads == doctest::Approx(0.20f));
    auto adsRows = adsMod->getPropertyDiagramsData(*dummyItem, gd, prop);
    REQUIRE(adsRows.size() == 1);
    CHECK(adsRows[0].titleKey == "gui.tacz.gun_refit.property_diagrams.ads");
    CHECK(adsRows[0].modifier == doctest::Approx(-0.05f));
}

TEST_CASE("Public API Phase 4 animation interpolators, state machine, and glTF types") {
    using namespace tacz::api::client::animation::interpolator;
    using namespace tacz::api::client::animation::statemachine;
    using namespace tacz::api::client::animation::gltf;

    using Content  = tacz::api::client::animation::AnimationChannelContent;
    using LerpMode = Content::LerpMode;
    auto content   = [](std::vector<std::vector<float>> values, std::vector<LerpMode> modes = {}) {
        auto c    = std::make_shared<Content>();
        c->values = std::move(values);
        c->lerpModes = std::move(modes);
        return std::shared_ptr<Content const>(c);
    };

    // Linear: post of `from` (6-wide), pre of `to`, always three components
    Linear linear;
    CHECK(linear.interpolate(0, 1, 0.5f).empty()); // not compiled
    linear.compile(content({{9.0f, 9.0f, 9.0f, 0.0f, 0.0f, 0.0f}, {10.0f, 20.0f, 30.0f, 7.0f, 7.0f, 7.0f}}));
    auto out = linear.interpolate(0, 1, 0.25f);
    REQUIRE(out.size() == 3);
    CHECK(out[0] == doctest::Approx(2.5f));
    CHECK(out[1] == doctest::Approx(5.0f));
    CHECK(out[2] == doctest::Approx(7.5f));
    CHECK(linear.interpolate(1, 1, 0.5f) == std::vector<float>{7.0f, 7.0f, 7.0f}); // from == to: the post value
    auto linearCopy = linear.clone();
    CHECK(linearCopy->interpolate(0, 1, 0.25f) == out);

    // Step: post of `from` until alpha reaches 1, then pre of `to`
    Step step;
    step.compile(content({{1.0f, 2.0f, 3.0f, 4.0f, 5.0f, 6.0f}, {7.0f, 8.0f, 9.0f, 0.0f, 0.0f, 0.0f}}));
    CHECK(step.interpolate(0, 1, 0.5f) == std::vector<float>{4.0f, 5.0f, 6.0f});
    CHECK(step.interpolate(0, 1, 1.0f) == std::vector<float>{7.0f, 8.0f, 9.0f});

    // SLerp (identity -> 90deg around Y)
    SLerp slerp;
    slerp.compile(content({{0.0f, 0.0f, 0.0f, 1.0f}, {0.0f, 0.70710678f, 0.0f, 0.70710678f}}));
    out = slerp.interpolate(0, 1, 0.5f);
    REQUIRE(out.size() == 4);
    CHECK(out[1] == doctest::Approx(0.38268343f).epsilon(0.001));
    CHECK(out[3] == doctest::Approx(0.92387953f).epsilon(0.001));

    // Spline is an unfinished stub in TaCZ 1.2.0
    Spline spline;
    spline.compile(content({{0.0f, 0.0f, 0.0f}, {1.0f, 0.0f, 0.0f}}));
    CHECK(spline.interpolate(0, 1, 0.5f) == std::vector<float>{0.0f, 0.0f, 0.0f, 1.0f});
    CHECK(dynamic_cast<Linear*>(fromInterpolation(InterpolatorType::LINEAR).get()));
    CHECK(dynamic_cast<SLerp*>(fromInterpolation(InterpolatorType::SLERP).get()));
    CHECK(dynamic_cast<Step*>(fromInterpolation(InterpolatorType::STEP).get()));
    CHECK(dynamic_cast<Spline*>(fromInterpolation(InterpolatorType::SPLINE).get()));

    // CustomInterpolator
    CustomInterpolator custom;
    custom.compile(content({{0.0f, 0.0f, 0.0f}, {1.0f, 2.0f, 3.0f}}, {LerpMode::LINEAR, LerpMode::LINEAR}));
    out = custom.interpolate(0, 1, 0.5f);
    REQUIRE(out.size() == 3);
    CHECK(out[0] == doctest::Approx(0.5f));
    CHECK(out[2] == doctest::Approx(1.5f));
    // Catmull-Rom (Hermite with the neighbours' half differences): collinear keys stay on the line
    custom.compile(content({{0.0f, 0.0f, 0.0f}, {1.0f, 0.0f, 0.0f}, {2.0f, 0.0f, 0.0f}, {3.0f, 0.0f, 0.0f}},
        {LerpMode::CATMULLROM, LerpMode::CATMULLROM, LerpMode::CATMULLROM, LerpMode::CATMULLROM}));
    CHECK(custom.interpolate(1, 2, 0.5f)[0] == doctest::Approx(1.5f));
    custom.compile(content({{0.0f, 0.0f, 0.0f}, {1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
        {LerpMode::CATMULLROM, LerpMode::LINEAR, LerpMode::LINEAR}));
    // from=0 reuses itself as the previous key: y = {0, 0, 1, 0} -> h2 * 1 + h3 * 0.5 at t = 0.5
    CHECK(custom.interpolate(0, 1, 0.5f)[0] == doctest::Approx(0.5625f));
    // Spherical linear between two Euler keys becomes a quaternion slerp
    custom.compile(content({{0.0f, 0.0f, 0.0f}, {0.0f, 1.5707964f, 0.0f}},
        {LerpMode::SPHERICAL_LINEAR, LerpMode::SPHERICAL_LINEAR}));
    out = custom.interpolate(0, 1, 0.5f);
    REQUIRE(out.size() == 4);
    CHECK(out[1] == doctest::Approx(0.38268343f).epsilon(0.001));
    // Squad between identical keys stays put
    custom.compile(content({{0.0f, 0.0f, 0.0f, 1.0f}, {0.0f, 0.0f, 0.0f, 1.0f}},
        {LerpMode::SPHERICAL_SQUAD, LerpMode::SPHERICAL_SQUAD}));
    out = custom.interpolate(0, 1, 0.3f);
    REQUIRE(out.size() == 4);
    CHECK(out[3] == doctest::Approx(1.0f));
    CHECK(custom.interpolate(0, 5, 0.3f).empty());

    // Generic AnimationStateMachine transition
    struct TestCtx : AnimationStateContext {
        int entries = 0;
        int exits   = 0;
        int updates = 0;
    };
    struct StateB final : AnimationState<TestCtx> {
        void entryAction(TestCtx& c) override { ++c.entries; }
        void update(TestCtx& c) override { ++c.updates; }
    };
    struct StateA final : AnimationState<TestCtx> {
        void entryAction(TestCtx& c) override { ++c.entries; }
        void exitAction(TestCtx& c) override { ++c.exits; }
        std::shared_ptr<AnimationState<TestCtx>> transition(TestCtx&, std::string const& cond) override {
            return cond == "go" ? std::make_shared<StateB>() : nullptr;
        }
    };

    auto controller = tacz::api::client::animation::Animations::createControllerFromJson(
        R"({"animations":{"idle":{"loop":true,"bones":{"root":{"position":[16,0,0]}}}}})"
    );
    REQUIRE(controller);
    TestCtx                        ctx;
    AnimationStateMachine<TestCtx> sm(*controller);
    CHECK_THROWS_AS(sm.initialize(), std::logic_error); // no context
    CHECK_THROWS_AS(ctx.runAnimation("idle", 0, false, 2, 0), std::logic_error); // not bound
    sm.setContext(ctx);
    CHECK(ctx.getStateMachine() == &sm);
    CHECK(controller->getUpdatingTrackArray() == &ctx.getTrackArray());
    int suppliedTimes = 0;
    sm.setStatesSupplier([&] {
        ++suppliedTimes;
        return std::vector<std::shared_ptr<AnimationState<TestCtx>>>{std::make_shared<StateA>()};
    });
    CHECK_THROWS_AS(sm.exit(), std::logic_error); // not initialized
    sm.initialize();
    CHECK_THROWS_AS(sm.initialize(), std::logic_error);
    CHECK_THROWS_AS(sm.setContext(ctx), std::logic_error); // initialized
    CHECK(sm.isInitialized());
    CHECK(ctx.entries == 1);
    sm.trigger("go");
    CHECK(ctx.exits == 1);
    CHECK(ctx.entries == 2);
    sm.update();
    CHECK(ctx.updates == 1);
    sm.visualUpdate();
    CHECK(ctx.updates == 2);
    sm.exit();
    CHECK_FALSE(sm.isInitialized());
    sm.initialize(); // fresh states from the supplier
    CHECK(suppliedTimes == 2);
    CHECK(ctx.entries == 3);
    sm.exit();

    // The context's own track array drives the controller
    int line  = ctx.addTrackLine();
    int track = ctx.getAsSingletonTrack(line);
    CHECK(track == 0);
    CHECK(ctx.getTrack(line, 0) == 0);
    CHECK(ctx.getTrack(line, 1) == -1);
    CHECK(ctx.isStopped(track));
    CHECK(ctx.findIdleTrack(line, false) == track);
    ctx.runAnimation("idle", track, false, 2, 0);
    CHECK_THROWS_AS(ctx.runAnimation("idle", track, false, 3, 0), std::out_of_range);
    CHECK_FALSE(ctx.isStopped(track));
    CHECK(ctx.isPause(track)); // Java: !isPausing
    CHECK(ctx.hasAnimationPrototype("idle"));
    CHECK(ctx.findIdleTrack(line, false) == 1); // busy -> a new track
    struct RootListener final : tacz::api::client::animation::AnimationListener {
        std::vector<float> last;
        int                pushes = 0;
        void update(std::vector<float> const& values, bool) override { last = values, ++pushes; }
        std::vector<float> initialValue() const override { return {0, 0, 0}; }
        tacz::api::client::animation::ChannelType getType() const override {
            return tacz::api::client::animation::ChannelType::TRANSLATION;
        }
    };
    auto pose = controller->update();
    REQUIRE(pose.size() == 1);
    CHECK((*pose[0].pose.translation)[0] == doctest::Approx(1.0f));
    sm.setExitingTime(500);
    CHECK(sm.getExitingTime() >= AnimationStateMachine<TestCtx>::nowMillis() + 400);

    // Another machine cannot take a bound context; destroying the machine unbinds it
    {
        AnimationStateMachine<TestCtx> other(*controller);
        CHECK_THROWS_AS(other.setContext(ctx), std::logic_error);
    }
    {
        TestCtx temp;
        {
            AnimationStateMachine<TestCtx> owner(*controller);
            owner.setContext(temp);
            CHECK(controller->getUpdatingTrackArray() == &temp.getTrackArray());
            CHECK_THROWS_AS(ctx.addTrackLine(), TrackArrayMismatchException); // the controller follows `temp`
        }
        CHECK(temp.getStateMachine() == nullptr);
        CHECK(controller->getUpdatingTrackArray() == nullptr);
    }

    // AnimationListenerSupplier: one listener per channel, a push per track update
    struct Supplier final : tacz::api::client::animation::AnimationListenerSupplier {
        std::shared_ptr<RootListener> root = std::make_shared<RootListener>();
        std::shared_ptr<tacz::api::client::animation::AnimationListener>
        supplyListeners(std::string_view node, tacz::api::client::animation::ChannelType type) override {
            return node == "root" && type == tacz::api::client::animation::ChannelType::TRANSLATION ? root : nullptr;
        }
    };
    auto supplier  = std::make_shared<Supplier>();
    auto listening = tacz::api::client::animation::Animations::createControllerFromJson(
        R"({"animations":{"idle":{"loop":true,"bones":{"root":{"position":[16,0,0]}}}}})", supplier
    );
    REQUIRE(listening);
    int lt = listening->assignNewTrack(listening->addTrackLine());
    listening->runAnimation("idle", lt, true, tacz::api::client::animation::PlayType::LOOP);
    (void)listening->update();
    CHECK(supplier->root->pushes == 1);
    REQUIRE(supplier->root->last.size() == 3);
    CHECK(supplier->root->last[0] == doctest::Approx(1.0f));
    listening->updateSoundOnly();
    CHECK(supplier->root->pushes == 1);
    CHECK_FALSE(tacz::api::client::animation::Animations::createControllerFromJson("{}"));
    CHECK_FALSE(tacz::api::client::animation::Animations::createControllerFromJson("not json"));

    // glTF data view smoke check
    AnimationModel gltfAnim;
    gltfAnim.name = "shoot";
    ChannelModel ch;
    ch.targetNodeName        = "bolt";
    ch.path                  = "translation";
    ch.sampler.interpolation = GltfInterpolation::LINEAR;
    gltfAnim.channels.push_back(std::move(ch));
    CHECK(gltfAnim.channels.size() == 1);
}
