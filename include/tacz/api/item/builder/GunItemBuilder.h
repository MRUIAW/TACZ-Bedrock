#pragma once

#include <algorithm>
#include <map>

#include "tacz/api/Macro.h"
#include "tacz/api/ResourceLocation.h"
#include "tacz/api/item/FireMode.h"
#include "tacz/api/item/attachment/AttachmentType.h"

class ItemStack;

namespace tacz::api::item::builder {

/// 枪械物品构建器：链式设置后用 `build()` / `forceBuild()` 生成 `tacz:modern_kinetic_gun` 物品堆。
/// 构建会创建 `ItemStack` 并读取枪包快照：请在游戏线程调用。
/// 对应 Java：com.tacz.guns.api.item.builder.GunItemBuilder
class GunItemBuilder {
    int                                              mCount          = 1;
    int                                              mAmmoCount      = 0;
    bool                                             mHeatData       = false;
    ResourceLocation                                 mGunId;
    FireMode                                         mFireMode       = FireMode::UNKNOWN;
    bool                                             mBulletInBarrel = false;
    std::map<AttachmentType, ResourceLocation>       mAttachments;
    std::map<AttachmentType, ResourceLocation>       mVirtualAttachments;

    GunItemBuilder() = default;

public:
    /// 创建一个新的构建器：数量 1、弹药 0、开火模式 `UNKNOWN`、膛内无弹、无热量数据、无配件，枪械 ID 为空。
    [[nodiscard]] static GunItemBuilder create() { return GunItemBuilder{}; }

    /// 设置物品数量，小于 1 时取 1。
    GunItemBuilder& setCount(int count) {
        mCount = (std::max)(count, 1);
        return *this;
    }

    /// 设置枪内弹药数（写入 `GunCurrentAmmoCount`），负数取 0；不按弹匣容量钳上限。
    GunItemBuilder& setAmmoCount(int count) {
        mAmmoCount = (std::max)(count, 0);
        return *this;
    }

    /// 设置枪械 ID（写入 `GunId`）。
    GunItemBuilder& setId(ResourceLocation id) {
        mGunId = std::move(id);
        return *this;
    }

    /// 设置开火模式（写入 `GunFireMode`）。保持 `UNKNOWN` 时 `build()` 会改用该枪的第一个开火模式，见 `build()`。
    GunItemBuilder& setFireMode(FireMode fireMode) {
        mFireMode = fireMode;
        return *this;
    }

    /// 设置枪膛内是否有子弹（写入 `HasBulletInBarrel`）。
    GunItemBuilder& setAmmoInBarrel(bool ammoInBarrel) {
        mBulletInBarrel = ammoInBarrel;
        return *this;
    }

    /// 指定某个类型要安装的配件 ID（同类型重复调用会覆盖）。
    /// 与 Java 不同：`AttachmentType::NONE` 会被忽略。
    GunItemBuilder& putAttachment(AttachmentType type, ResourceLocation attachmentId) {
        if (type != AttachmentType::NONE) {
            mAttachments[type] = std::move(attachmentId);
        }
        return *this;
    }

    /// 用给定的表整体替换要安装的配件（不是合并，同 Java）。
    GunItemBuilder& putAllAttachment(std::map<AttachmentType, ResourceLocation> attachments) {
        mAttachments = std::move(attachments);
        return *this;
    }

    /// 用给定的表整体替换\"虚拟原厂配件\"：安装时配件的 `tag` 带 `VirtualOemAttachment:1b` 标记
    /// （对应 Java 的 `VirtualOemAttachment.mark`）；同类型已通过 `putAttachment` 指定真实配件时跳过。
    GunItemBuilder& putAllVirtualAttachment(std::map<AttachmentType, ResourceLocation> attachments) {
        mVirtualAttachments = std::move(attachments);
        return *this;
    }

    /// 为真时构建出的枪写入 `HeatAmount = 0`，即带上热量数据（`IGun::hasHeatData` 为真）。
    GunItemBuilder& setHeatData(bool heatData) {
        mHeatData = heatData;
        return *this;
    }

    /// 先确认枪械 ID 已在当前加载的枪包注册表中，再构建枪械物品堆（内容同 `forceBuild()`）。
    /// 枪械 ID 为空、枪包未加载或 ID 未注册时返回空物品。在 `forceBuild()` 的基础上还会：
    /// - 开火模式为 `UNKNOWN` 时改用该枪的第一个开火模式（基岩版 NBT 不保存 `UNKNOWN`，和新给予的枪一致）；
    /// - 为还没有配件的槽位装上枪包内置配件的默认配件（带 `VirtualOemAttachment` 标记）。
    /// 与 Java 不同：Java 的 `build()` 不写热量数据，这里 `setHeatData(true)` 在 `build()` 中同样生效；
    /// 以上两项补全也是基岩版额外做的。
    TACZ_NDAPI ItemStack build() const;

    /// 不检查枪械 ID 是否已注册，直接构建枪械物品堆（可能得到功能不完整的物品）：
    /// 写入 `GunId`、`GunFireMode`（`UNKNOWN` 也原样写入）、`GunCurrentAmmoCount`、`HasBulletInBarrel`，
    /// 需要时写入 `HeatAmount`；然后先装虚拟原厂配件、再装真实配件，每个配件都必须通过 `IGun::allowAttachment`
    /// 且类型与键一致，否则跳过（因此 ID 未注册的枪不会装上任何配件）。配件存为
    /// `Attachment<TYPE> = {id:"tacz:attachment", Count:1b, tag:{AttachmentId:...}}`。
    /// 物品类型 `tacz:modern_kinetic_gun` 不存在（行为包未加载）时返回空物品。
    TACZ_NDAPI ItemStack forceBuild() const;
};

} // namespace tacz::api::item::builder
