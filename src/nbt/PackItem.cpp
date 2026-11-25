#include "nbt/PackItem.h"
#include "debug/InventoryWatch.h"
#include "gun/WorkbenchCraft.h"
#include "nbt/AmmoItem.h"
#include "nbt/InventorySync.h"
#include "nbt/StackLimitProbe.h"
#include "ll/api/memory/Hook.h"
#include "mc/world/item/ItemStack.h"
#include "mc/world/actor/player/Player.h"
#include "mc/world/actor/player/Inventory.h"
#include "mc/deps/nbt/CompoundTag.h"
#include "mc/deps/nbt/CompoundTagVariant.h"
#include "mc/deps/nbt/StringTag.h"
#include "mc/deps/nbt/IntTag.h"
#include "mc/deps/nbt/ByteTag.h"
#include "mc/deps/nbt/ShortTag.h"
#include "mc/deps/nbt/Int64Tag.h"
#include "mc/deps/nbt/FloatTag.h"
#include "mc/deps/nbt/DoubleTag.h"
#include "mod/TaczMod.h"
#ifdef TACZ_CLIENT
#include "client/gameplay/ClientShooter.h"
#include "mc/locale/I18n.h"
#include "mc/locale/Localization.h"
#include "mc/safety/RedactableString.h"
#include "pack/ItemTooltip.h"
#include "client/ui/GunHud.h"
#include <atomic>
#include <cmath>
#include <limits>
#include <map>
#include <mutex>
#include <utility>
#endif
#include "ll/api/service/Bedrock.h"
#include <type_traits>
namespace tacz::nbt {
std::optional<pack::ItemIdentity> readItemIdentity(ItemStackBase const& item) {
    if (item.isNull() || !item.mUserData) return std::nullopt;
    for (auto kind:{pack::ItemKind::Gun,pack::ItemKind::Ammo,pack::ItemKind::Attachment}) {
        auto key=pack::identityKey(kind);
        if (item.mUserData->contains(key,Tag::String))
            if (auto id=pack::ResourceId::parse(static_cast<std::string const&>((*item.mUserData)[key]))) return pack::ItemIdentity{kind,*id};
    }
    return std::nullopt; // legacy vanilla stacks with TACZ identity stay readable
}
std::optional<pack::ResourceId> readBlockId(ItemStackBase const& item) {
    if (item.isNull() || !item.mUserData) return std::nullopt;
    if (item.mUserData->contains("BlockId", Tag::String)) {
        return pack::ResourceId::parse(static_cast<std::string const&>((*item.mUserData)["BlockId"]));
    }
    return std::nullopt;
}
std::optional<pack::ResourceId> resolvedBlockId(ItemStackBase const& item) {
    if (item.isNull()) return std::nullopt;
    auto const& typeName = item.getTypeName();
    if (!gun::workbench::isWorkbenchBlockName(typeName)) return std::nullopt;
    if (auto id = readBlockId(item)) return id;
    return gun::workbench::defaultPackBlockIdForBlockName(typeName);
}
void writeBlockId(ItemStack& item, pack::ResourceId const& id) {
    auto tag          = item.mUserData ? item.mUserData->clone() : std::make_unique<CompoundTag>();
    (*tag)["BlockId"] = StringTag{id.toString()};
    item.setUserData(std::move(tag));
}
std::optional<pack::ResourceId> readAttachmentId(ItemStackBase const& item) {
    auto identity=readItemIdentity(item);
    return identity && identity->kind==pack::ItemKind::Attachment ? std::optional(identity->id) : std::nullopt;
}
void writeAttachmentId(ItemStack& item,pack::ResourceId const& id) {
    auto tag=item.mUserData ? item.mUserData->clone() : std::make_unique<CompoundTag>();
    (*tag)["AttachmentId"]=StringTag{id.toString()}; item.setUserData(std::move(tag));
}
bool giveGun(Player& player,pack::ResourceId const& id) {
    auto const& packs=TaczMod::getInstance().gunPacks();
    auto gun=packs.gun(id); if (!gun) return false;
    ItemStack stack;
    stack.reinit(std::string(pack::itemType(pack::ItemKind::Gun)),1,0);
    if (stack.isNull()) return false; // missing BP: never silently substitute vanilla
    auto values=pack::itemUserData({pack::ItemKind::Gun,id},&gun->data);
    auto tag=std::make_unique<CompoundTag>();
    for (auto it=values.begin();it!=values.end();++it) {
        if (it->is_boolean()) (*tag)[it.key()]=ByteTag{it->get<bool>() ? 1 : 0};
        else if (it->is_number_integer()) (*tag)[it.key()]=IntTag{it->get<int>()};
        else if (it->is_number_float()) (*tag)[it.key()]=FloatTag{it->get<float>()};
        else (*tag)[it.key()]=StringTag{it->get<std::string>()};
    }
    // No language-fixed display.Name: clients resolve the pack name at hover time.
    stack.setUserData(std::move(tag));
    auto& inventory=player.getInventory();
    std::vector<ItemStack> before;
    for (int slot=0;slot<inventory.getContainerSize();++slot) before.emplace_back(inventory.getItem(slot));
    // Native insertion, without addAndRefresh's unrelated full-container resend.
    bool added;
    { debug::invwatch::ModWriteScope modWrite{"give-gun/new-instance",-1,&inventory};
      added=inventory.add(stack); }
    for (int slot=0;slot<int(before.size());++slot) if (before[slot].isNull() && !inventory.getItem(slot).isNull())
        sendTrackedInventorySlot(player,slot,0,"give-gun/native-add");
    return added || stack.isNull() || player.drop(stack,false); // one gun: no partial insertion
}
bool giveAttachment(Player& player,pack::ResourceId const& id) {
    if (!TaczMod::getInstance().gunPacks().attachment(id)) return false;
    ItemStack stack;
    stack.reinit(std::string(pack::itemType(pack::ItemKind::Attachment)),1,0);
    if (stack.isNull()) return false;
    writeAttachmentId(stack,id);
    auto& inventory=player.getInventory();
    std::vector<ItemStack> before;
    for (int slot=0;slot<inventory.getContainerSize();++slot) before.emplace_back(inventory.getItem(slot));
    bool added;
    { debug::invwatch::ModWriteScope modWrite{"give-attachment/new-instance",-1,&inventory};
      added=inventory.add(stack); }
    for (int slot=0;slot<int(before.size());++slot) if (before[slot].isNull() && !inventory.getItem(slot).isNull())
        sendTrackedInventorySlot(player,slot,0,"give-attachment/native-add");
    return added || stack.isNull() || player.drop(stack,false);
}
namespace {
#ifdef TACZ_CLIENT
static_assert(std::is_same_v<decltype(&ItemStackBase::getHoverName),std::string (ItemStackBase::*)() const>);
#endif
#ifdef TACZ_CLIENT
std::string currentLanguage() {
    return getI18n().getCurrentLanguage()->getFullLanguageCode(); // SDK returns not_null
}
std::string realCustomName(ItemStackBase const& stack) {
    auto name=stack.getCustomName();
    if (!name.empty() && stack.mUserData && stack.mUserData->contains("TaczAutoName",Tag::String)
        && name==static_cast<std::string const&>((*stack.mUserData)["TaczAutoName"])) return {};
    return name;
}
std::optional<std::string> resolvedName(ItemStackBase const& stack) {
    if (!client::shooter::worldToken()) return std::nullopt;
    auto const& packs  = TaczMod::getInstance().gunPacks();
    auto        custom = realCustomName(stack);
    auto        locale = currentLanguage();
    if (auto identity = readItemIdentity(stack)) {
        auto name = custom.empty() ? pack::itemName(packs, *identity, locale) : custom;
        static std::atomic<int> samples = 0;
        if (samples.fetch_add(1) < 12) TaczMod::getInstance().getSelf().getLogger().info(
            "[pack-items] name id={} language={} text={}", identity->id.toString(), locale, name);
        return name;
    }
    if (auto blockId = resolvedBlockId(stack)) {
        if (!custom.empty()) return custom;
        if (auto const* block = packs.block(*blockId); block && !block->index.name.empty()) {
            return pack::lookupTranslation(packs.languages(), block->index.name, locale);
        }
        return std::nullopt;
    }
    return std::nullopt;
}
LL_TYPE_INSTANCE_HOOK(PackHoverName,ll::memory::HookPriority::Normal,ItemStackBase,&ItemStackBase::getHoverName,std::string) {
    auto name=resolvedName(*this); return name ? "§r§f"+pack::stripFormatting(*name) : origin();
}
using Redacted=Bedrock::Safety::RedactableString;
static_assert(std::is_convertible_v<IntTag,int> && !std::is_convertible_v<IntTag,double>);
static_assert(std::is_convertible_v<ByteTag,int> && !std::is_convertible_v<ByteTag,double>);
static_assert(std::is_same_v<decltype(&ItemStackBase::getName),std::string (ItemStackBase::*)() const>);
static_assert(std::is_same_v<decltype(&ItemStackBase::getRedactedHoverName),Redacted (ItemStackBase::*)() const>);
static_assert(std::is_same_v<decltype(&ItemStackBase::getRedactedName),Redacted (ItemStackBase::*)() const>);
static_assert(std::is_same_v<decltype(&ItemStackBase::getFormattedHovertext),Redacted (ItemStackBase::*)(Level&,bool) const>);
static_assert(std::is_same_v<decltype(&Localization::getFullLanguageCode),std::string (Localization::*)() const>);
LL_TYPE_INSTANCE_HOOK(PackName,ll::memory::HookPriority::Normal,ItemStackBase,&ItemStackBase::getName,std::string) {
    auto name=resolvedName(*this); return name ? "§r§f"+pack::stripFormatting(*name) : origin();
}
LL_TYPE_INSTANCE_HOOK(PackRedactedHover,ll::memory::HookPriority::Normal,ItemStackBase,&ItemStackBase::getRedactedHoverName,Redacted) {
    auto name=resolvedName(*this); return name ? Redacted("§r§f"+pack::stripFormatting(*name)) : origin();
}
LL_TYPE_INSTANCE_HOOK(PackRedactedName,ll::memory::HookPriority::Normal,ItemStackBase,&ItemStackBase::getRedactedName,Redacted) {
    auto name=resolvedName(*this); return name ? Redacted("§r§f"+pack::stripFormatting(*name)) : origin();
}
struct MemoizedAttachmentTooltip {
    pack::AttachmentRichTooltip attachment;
    pack::AttachmentTooltipVariants variants;
    size_t collapsedLines=0;
    size_t expandedLines=0;
};
std::mutex attachmentMemoMutex;
uint64_t attachmentMemoGeneration=0;
std::map<std::pair<std::string,pack::ResourceId>,MemoizedAttachmentTooltip> attachmentMemo;
constexpr size_t AttachmentMemoLimit=4096;
void clearAttachmentMemo() {
    std::lock_guard lock(attachmentMemoMutex);
    attachmentMemo.clear();
    attachmentMemoGeneration=0;
}
LL_TYPE_INSTANCE_HOOK(PackTooltip,ll::memory::HookPriority::Normal,ItemStackBase,&ItemStackBase::getFormattedHovertext,Redacted,Level& level,bool category) {
    if (!client::shooter::worldToken()) return origin(level,category);
    auto identity=readItemIdentity(*this);
    if (!identity) {
        auto blockId = resolvedBlockId(*this);
        if (!blockId) return origin(level,category);
        try {
            auto const& packs = TaczMod::getInstance().gunPacks();
            auto const* block = packs.block(*blockId);
            if (!block) return origin(level, category);
            auto const locale     = currentLanguage();
            auto const customName = realCustomName(*this);
            auto const lore       = getCustomLore();
            std::string title     = customName.empty()
                                      ? pack::stripFormatting(pack::lookupTranslation(packs.languages(), block->index.name, locale))
                                      : customName;
            std::string text      = (customName.empty() ? "§r§f" : "§r§o§f") + title + "§r";
            if (block->index.tooltip) {
                std::string desc = pack::lookupTranslation(packs.languages(), *block->index.tooltip, locale);
                size_t      pos  = 0;
                while (pos <= desc.size()) {
                    size_t const     nl   = desc.find('\n', pos);
                    std::string_view line = nl == std::string::npos
                                              ? std::string_view(desc).substr(pos)
                                              : std::string_view(desc).substr(pos, nl - pos);
                    if (!line.empty() && line.back() == '\r') line.remove_suffix(1);
                    if (!line.empty()) text += "\n§r§7" + pack::stripFormatting(line) + "§r";
                    if (nl == std::string::npos) break;
                    pos = nl + 1;
                }
            }
            for (auto const& line : lore) text += "\n§r§7" + line + "§r";
            if (auto const* info = packs.packInfo(blockId->ns)) {
                auto packTitle = pack::stripFormatting(pack::lookupTranslation(packs.languages(), info->name, locale));
                if (!packTitle.empty()) text += "\n§r§9§o" + packTitle + "§r";
            }
            return Redacted(text);
        } catch (...) {
            return origin(level, category);
        }
    }
    try {
        auto locale=currentLanguage();
        pack::TooltipState state;
        state.attachmentShift=client::shooter::tooltipShiftHeld();
        client::hud::traceTooltipGeneration(identity->id.toString(),state.attachmentShift);
        if (mUserData) {
            auto number=[&](std::string_view key,int fallback=0) {
                if (!mUserData->contains(key)) return fallback;
                auto const& value=(*mUserData)[key];
                switch(value.index()) {
                case Tag::Byte: return pack::tooltipTagInteger(value.get<ByteTag>());
                case Tag::Short: return pack::tooltipTagInteger(value.get<ShortTag>());
                case Tag::Int: return pack::tooltipTagInteger(value.get<IntTag>());
                case Tag::Int64: return pack::tooltipTagInteger(value.get<Int64Tag>());
                case Tag::Float: return pack::tooltipTagInteger(value.get<FloatTag>());
                case Tag::Double: return pack::tooltipTagInteger(value.get<DoubleTag>());
                default: return fallback;
                }
            };
            state.ammo=number("GunCurrentAmmoCount"); state.chamber=number("HasBulletInBarrel")!=0;
            state.hideFlags=static_cast<unsigned>(number("HideFlags")); // Java item default=0, any numeric tag
            if (identity->kind==pack::ItemKind::Attachment && mUserData->contains("LaserColor",Tag::Int)) state.laserColor=number("LaserColor");
            if (mUserData->contains("DummyAmmo",Tag::Int)) state.dummy=number("DummyAmmo");
            if (mUserData->contains("GunFireMode",Tag::String)) {
                std::string mode=static_cast<std::string const&>((*mUserData)["GunFireMode"]);
                if (mode=="AUTO") state.mode=pack::FireMode::Auto;
                if (mode=="SEMI") state.mode=pack::FireMode::Semi;
                if (mode=="BURST") state.mode=pack::FireMode::Burst;
            }
        }
        auto const& packs=TaczMod::getInstance().gunPacks();
        auto const customName=realCustomName(*this);
        auto const lore=getCustomLore();
        std::string text;
        size_t lineCount=0;
        if (identity->kind==pack::ItemKind::Attachment) {
            pack::AttachmentRichTooltip attachment;
            pack::AttachmentTooltipVariants variants;
            bool const cacheable=customName.empty() && lore.empty() && !state.laserColor;
            auto const packGeneration=packs.generation();
            if (cacheable) {
                std::lock_guard lock(attachmentMemoMutex);
                if (attachmentMemoGeneration!=packGeneration) {
                    attachmentMemo.clear();
                    attachmentMemoGeneration=packGeneration;
                }
                if (auto it=attachmentMemo.find({locale,identity->id});it!=attachmentMemo.end()) {
                    attachment=it->second.attachment;
                    variants=it->second.variants;
                    lineCount=state.attachmentShift ? it->second.expandedLines : it->second.collapsedLines;
                }
            }
            if (attachment.upperLines.empty()) {
                attachment=pack::buildAttachmentTooltip(packs,identity->id,locale,state,customName,lore,false);
                attachment.upperLines.front()+=pack::tooltipIdentityMarker(identity->id.toString());
                pack::ItemTooltip const collapsed{attachment.textLines(false),std::nullopt};
                pack::ItemTooltip const expanded{attachment.textLines(true),std::nullopt};
                variants={collapsed.text(),expanded.text()};
                lineCount=(state.attachmentShift ? expanded : collapsed).lines.size();
                if (cacheable) {
                    std::lock_guard lock(attachmentMemoMutex);
                    if (attachmentMemoGeneration!=packGeneration) {
                        attachmentMemo.clear();
                        attachmentMemoGeneration=packGeneration;
                    }
                    if (attachmentMemo.size()>=AttachmentMemoLimit) attachmentMemo.clear();
                    attachmentMemo.insert_or_assign(std::pair{locale,identity->id},
                        MemoizedAttachmentTooltip{attachment,variants,collapsed.lines.size(),expanded.lines.size()});
                }
            }
            text=variants.select(state.attachmentShift);
            client::hud::rememberAttachmentTooltip(std::move(variants),std::move(attachment));
        } else {
            auto tooltip=pack::buildItemTooltip(packs,*identity,locale,state,customName);
            for (auto const& line:lore) tooltip.lines.push_back("§r§7"+line+"§r");
            text=tooltip.text();
            lineCount=tooltip.lines.size();
            if (tooltip.ammoIcon) client::hud::rememberTooltip(text,*tooltip.ammoIcon);
        }
        client::hud::rememberTooltipStyleItem(text,identity->kind);
        static std::atomic<int> samples=0;
        if (samples.fetch_add(1)<12) TaczMod::getInstance().getSelf().getLogger().info(
            "[pack-items] hover id={} language={} lines={} ammo={} chamber={} ammoTagPresent={} chamberTagPresent={} hideFlags={}",
            identity->id.toString(),locale,lineCount,state.ammo,state.chamber,
            mUserData && mUserData->contains("GunCurrentAmmoCount"),mUserData && mUserData->contains("HasBulletInBarrel"),state.hideFlags);
        return Redacted(text);
    } catch (std::exception const& e) {
        static std::atomic<bool> warned=false;
        if (!warned.exchange(true)) TaczMod::getInstance().getSelf().getLogger().warn("[pack-items] tooltip fallback: {}",e.what());
        return origin(level,category);
    }
}
#endif
bool nameHook=false,plainNameHook=false,redactedHoverHook=false,redactedNameHook=false,tooltipHook=false;
}
void enablePackItems() {
    enableAmmoInventory();
#ifdef TACZ_CLIENT
    nameHook=PackHoverName::hook()==0;
    plainNameHook=PackName::hook()==0;
    redactedHoverHook=PackRedactedHover::hook()==0;
    redactedNameHook=PackRedactedName::hook()==0;
    tooltipHook=PackTooltip::hook()==0;
#endif
    auto& mod=TaczMod::getInstance();
    mod.getSelf().getLogger().info("[pack-items] stackLimit=descriptor-bridge hoverName={} name={} redactedHover={} redactedName={} tooltip={}",nameHook,plainNameHook,redactedHoverHook,redactedNameHook,tooltipHook);
    for (auto const& [id,ammo]:mod.gunPacks().ammos()) if (ammo.index.stackSize>64)
        mod.getSelf().getLogger().warn("[pack-items] {} stack_size={} exceeds Bedrock1..64; using64",id.toString(),ammo.index.stackSize);
}
void disablePackItems() {
    disableAmmoInventory();
#ifdef TACZ_CLIENT
    clearAttachmentMemo();
    if (nameHook) PackHoverName::unhook();
    if (plainNameHook) PackName::unhook();
    if (redactedHoverHook) PackRedactedHover::unhook();
    if (redactedNameHook) PackRedactedName::unhook();
    if (tooltipHook) PackTooltip::unhook();
#endif
    nameHook=plainNameHook=redactedHoverHook=redactedNameHook=tooltipHook=false;
}
void onPackReload() {
    clearStackLimitBridge();
#ifdef TACZ_CLIENT
    clearAttachmentMemo();
#endif
    auto& mod = TaczMod::getInstance();
    for (auto const& [id, ammo] : mod.gunPacks().ammos()) if (ammo.index.stackSize > 64)
        mod.getSelf().getLogger().warn("[pack-items] {} stack_size={} exceeds Bedrock1..64; using64", id.toString(), ammo.index.stackSize);
}
}
