#include <doctest/doctest.h>
#include <ostream>

#include "tacz/api/DefaultAssets.h"
#include "tacz/api/LogicalSide.h"
#include "tacz/api/Macro.h"
#include "tacz/api/ResourceLocation.h"
#include "tacz/api/TimelessAPI.h"
#include "tacz/api/entity/IGunOperator.h"
#include "tacz/api/entity/ReloadState.h"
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
#include "tacz/api/item/nbt/AmmoBoxItemDataAccessor.h"
#include "tacz/api/item/nbt/AmmoItemDataAccessor.h"
#include "tacz/api/item/nbt/AttachmentItemDataAccessor.h"
#include "tacz/api/item/nbt/BlockItemDataAccessor.h"
#include "tacz/api/item/nbt/GunItemDataAccessor.h"
#include "tacz/api/item/nbt/ItemDataAccessor.h"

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
}

TEST_CASE("Public API FireMode and AttachmentType conversions") {
    using namespace tacz::api::item;

    CHECK(fireModeFromName("AUTO") == FireMode::AUTO);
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
}
