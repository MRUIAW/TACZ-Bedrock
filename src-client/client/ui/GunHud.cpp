#include "client/ui/GunHud.h"
#include "client/ui/UiImages.h"
#include "client/render/WorkbenchRenderer.h"
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <atomic>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <limits>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <type_traits>
#include <vector>
#include <Windows.h>
#include <stb_image.h>
#include "ll/api/event/EventBus.h"
#include "ll/api/event/ListenerBase.h"

#include "ll/api/event/render/UIRenderEvent.h"
#include "ll/api/io/Logger.h"
#include "ll/api/thread/ClientThreadExecutor.h"
#include "mc/locale/I18n.h"
#include "mc/locale/Localization.h"
#include "mc/client/game/IClientInstance.h"
#include "mc/client/game/IMinecraftGame.h"
#include "mc/client/options/IOptionRegistry.h"
#include "mc/client/gui/CaretMeasureData.h"
#include "mc/client/gui/Font.h"
#include "mc/client/gui/FontHandle.h"
#include "mc/client/gui/FontRepository.h"
#include "mc/client/gui/GuiData.h"
#include "mc/client/gui/TextMeasureData.h"
#include "mc/client/gui/controls/VisualTree.h"
#include "mc/client/gui/screens/ComponentRenderBatch.h"
#include "mc/client/gui/screens/ScreenView.h"
#include "mc/client/player/LocalPlayer.h"
#include "mc/client/renderer/BaseActorRenderContext.h"
#include "mc/client/renderer/RenderMaterialGroup.h"
#include "mc/client/renderer/actor/ItemRenderer.h"
#include "mc/client/renderer/game/GameRenderer.h"
#include "mc/client/renderer/screen/MinecraftUIRenderContext.h"
#include "mc/client/renderer/texture/TextureUVCoordinateSet.h"
#include "mc/client/renderer/TextureGroup.h"
#include "mc/client/gui/screens/ScreenContext.h"
#include "mc/client/renderer/Tessellator.h"
#include "mc/common/Globals.h"
#include "mc/common/SharedConstants.h"
#include "mc/deps/minecraft_renderer/framebuilder/FrameBuilder.h"
#include "mc/deps/core/container/Blob.h"
#include "mc/deps/core/file/PathView.h"
#include "mc/deps/core/image/Image.h"
#include "mc/deps/core/image/ImageFormat.h"
#include "mc/deps/core/image/ImageUsage.h"
#include "mc/deps/core/math/AlphaUsage.h"
#include "mc/deps/core/resource/ResourceLocation.h"
#include "mc/deps/core/resource/ResourceFileSystem.h"
#include "mc/deps/core/string/HashedString.h"
#include "mc/deps/core_graphics/ImageBuffer.h"
#include "mc/deps/core_graphics/TextureSetLayerType.h"
#include "mc/deps/minecraft_renderer/renderer/BedrockTextureData.h"
#include "mc/deps/minecraft_renderer/renderer/MaterialPtr.h"
#include "mc/deps/minecraft_renderer/renderer/Mesh.h"
#include "mc/deps/minecraft_renderer/renderer/TexturePtr.h"
#include "mc/deps/minecraft_renderer/resources/ClientTexture.h"
#include "mc/deps/minecraft_renderer/resources/ServerTexture.h"
#include "mc/deps/renderer/ShaderColor.h"
#include "mc/world/item/ItemStack.h"
#include "client/animation/GunAnimation.h"
#include "client/gameplay/ClientAim.h"
#include "client/gameplay/ClientShooter.h"
#include "client/sound/GunSound.h"
#include "model/GunHud.h"
#include "model/RenderResourceKey.h"
#include "model/TooltipStyle.h"
#include "mod/TaczMod.h"
#include "nbt/AmmoItem.h"
#include "gun/InventoryAmmoRules.h"
#include "nbt/GunItem.h"
#include "nbt/PackItem.h"
#include "ll/api/memory/Hook.h"
#include "mc/client/gui/controls/renderers/InventoryItemRenderer.h"
#include "mc/client/gui/controls/renderers/HoverTextRenderer.h"
#include "mc/client/gui/components/NinePatchLayer.h"
#include "mc/client/gui/controls/renderers/FlyingItem.h"
#include "mc/client/gui/controls/renderers/FlyingItemRenderer.h"
#include "mc/world/containers/SlotData.h"
#include "mc/client/gui/screens/UIScene.h"
#include "mc/client/gui/screens/controllers/ContainerScreenController.h"
#include "mc/world/actor/player/Inventory.h"
#include "mc/world/item/ItemGroup.h"
#include "mc/deps/minecraft_renderer/resources/OffscreenCaptureDescription.h"
#include "pack/ItemTooltip.h"
#include "mc/client/gui/controls/UIControl.h"
#include "model/GunHudLayout.h"
#include "model/HeatHud.h"
#include "model/ItemIcon.h"
#include "model/CursorIconDiagnostics.h"
#include "debug/RenderDebug.h"
#include "mc/deps/nbt/CompoundTag.h"
#include "mc/deps/nbt/CompoundTagVariant.h"
#include "net/HitFeedbackPacket.h"

namespace tacz::client::hud {
namespace {
using Clock=std::chrono::steady_clock;
namespace tip=model::tooltip;
int64_t nowMs() { return std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now().time_since_epoch()).count(); }
auto& logger() { return TaczMod::getInstance().getSelf().getLogger(); }
using DrawImage=void (MinecraftUIRenderContext::*)(mce::ClientTexture const&,glm::vec2 const&,glm::vec2 const&,glm::vec2 const&,glm::vec2 const&,bool);
using FlushImages=void (MinecraftUIRenderContext::*)(mce::Color const&,float,HashedString const&);
using Fill=void (MinecraftUIRenderContext::*)(RectangleArea const&,mce::Color const&,float);
using DrawText=void (MinecraftUIRenderContext::*)(Font&,RectangleArea const&,std::string&&,mce::Color const&,float,ui::TextAlignment,TextMeasureData const&,CaretMeasureData const&);
static_assert(std::is_same_v<decltype(&MinecraftUIRenderContext::drawImage),DrawImage>);
static_assert(std::is_same_v<decltype(&MinecraftUIRenderContext::flushImages),FlushImages>);
static_assert(std::is_same_v<decltype(&MinecraftUIRenderContext::fillRectangle),Fill>);
static_assert(std::is_same_v<decltype(static_cast<DrawText>(&MinecraftUIRenderContext::drawText)),DrawText>);
static_assert(std::is_same_v<decltype(&MinecraftUIRenderContext::getLineLength),int (MinecraftUIRenderContext::*)(Font&,std::string const&,float,bool) const>);
using GuiDataGetter=Bedrock::NotNullNonOwnerPtr<GuiData> (IClientInstance::*)();
static_assert(std::is_same_v<decltype(static_cast<GuiDataGetter>(&IClientInstance::getGuiData)),GuiDataGetter>);
static_assert(std::is_same_v<decltype(&IOptionRegistry::getHideHud),bool (IOptionRegistry::*)() const>);
static_assert(std::is_same_v<decltype(&SharedConstants::MajorVersion),int const& (*)()>);
static_assert(std::is_same_v<decltype(&SharedConstants::MinorVersion),int const& (*)()>);
static_assert(std::is_same_v<decltype(&SharedConstants::PatchVersion),int const& (*)()>);
static_assert(std::is_same_v<decltype(static_cast<float (Font::*)() const>(&Font::getScaleFactor)),float (Font::*)() const>);
static_assert(std::is_same_v<decltype(&Font::getWrapHeight),float (Font::*)() const>);
using FontSources=std::pair<Core::PathBuffer<std::string> const&,Core::PathBuffer<std::string> const&> (Font::*)() const;
static_assert(std::is_same_v<decltype(&Font::getFontSources),FontSources>);
constexpr mce::Color White{1.f,1.f,1.f,1.f},Gray{2.f/3,2.f/3,2.f/3,1.f};
struct Texture {
    bool failed=false;
    std::unique_ptr<ResourceLocation> location;
    std::optional<mce::TexturePtr> pointer;
};
auto& images=*new std::map<std::string,Texture>; // explicit release; no native destructor after engine shutdown
std::mutex cacheMutex,queueMutex;
uint64_t world=0,serial=0,boundPackGeneration=0,tooltipPackGeneration=0;
constexpr unsigned TooltipUploadsPerFrame=24,TextureUploadLogLimit=16;
unsigned loggedTextureUploads=0,tooltipUploadsRemaining=0; // cacheMutex
std::optional<std::chrono::nanoseconds> tooltipUploadFrame;
uintptr_t clientOwner=0;
std::optional<model::RenderResourceKey> resourceKey;
bool loggedGuiIcon=false; // cacheMutex, reset with the texture scope
struct TooltipBackground {
    std::string resourcePath="textures/ui/purpleBorder";
    ResourceFileSystem fs=ResourceFileSystem::UserPackage;
    tip::SliceStyle slice=tip::DefaultSliceStyle;
    bool fromNativeLayer=false;
};
struct CachedTooltipBackground {
    model::RenderResourceKey key;
    TooltipBackground background;
};
std::optional<CachedTooltipBackground> tooltipBackground; // cacheMutex
std::weak_ptr<mce::TextureGroup> textureOwner;
std::string crosshair="dot_1",ammoGun;
int64_t countAt=-1;
int reserve=0;
float heatScale=.25f;
uint64_t loggedHudRevision=~uint64_t(0);
std::atomic<bool> warned{false};
std::atomic<bool> enabled{false};
model::hud::HitMarker marker;
struct Hit { uint64_t world; int64_t at; pack::ResourceId gun; bool head,kill; };
std::vector<Hit> pending;
ll::event::ListenerPtr listener;
std::mutex tooltipDiagMutex;
std::atomic<int64_t> tooltipDiagUntil{0};
int64_t tooltipDiagStart=0,tooltipDiagLast=0;
uint64_t tooltipBuildCalls=0,tooltipRenderCalls=0,tooltipFontCalls=0;
std::atomic<uint64_t> tooltipUpdateCalls{0},tooltipSlotUpdateCalls{0};
std::atomic<bool> tooltipUpdateHook{false};
int tooltipUpdateHookCode=-1;
uint64_t tooltipUpdateStart=0,tooltipSlotUpdateStart=0; // tooltipDiagMutex
unsigned tooltipDiagLines=0;
std::set<std::string> tooltipDiagEdges;
enum class TooltipStyleKind { Gun, Ammo, NativeAttachment, Other, Inventory, Refit, Count };
constexpr unsigned TooltipStyleMaxLines=12;
constexpr size_t TooltipStyleMaxTextBytes=4096;
constexpr std::array TooltipStyleNames{"native-gun","native-ammo","native-attachment","native-other","inventory-self","refit-self"};
std::array<unsigned,static_cast<size_t>(TooltipStyleKind::Count)> tooltipStyleSamples{};
std::atomic<unsigned> tooltipStyleRemaining{0};
std::map<std::string,pack::ItemKind,std::less<>> tooltipStyleItems; // tooltipDiagMutex
uint64_t tooltipStyleWorld=0,tooltipStyleWindow=0; // tooltipDiagMutex

bool tooltipStyleActive() {
    return tooltipStyleRemaining.load(std::memory_order_relaxed) && nowMs()<tooltipDiagUntil.load(std::memory_order_relaxed);
}

void tooltipTrace(char const* phase,std::string const& id,bool shift,uintptr_t owner=0) {
    if (!tooltipDiagUntil.load(std::memory_order_relaxed)) return;
    std::lock_guard lock(tooltipDiagMutex);
    auto until=tooltipDiagUntil.load(); if (!until) return;
    auto now=nowMs();
    if (std::string_view(phase)=="generate") ++tooltipBuildCalls;
    if (std::string_view(phase)=="render") ++tooltipRenderCalls;
    if (std::string_view(phase)=="font") ++tooltipFontCalls;
    auto key=std::string(phase)+":"+id+":"+std::to_string(shift)+":"+std::to_string(owner);
    bool expired=now>=until;
    // One summary per second plus a bounded set of edges, never per-frame logs.
    bool edge=std::string_view(phase)!="font" && tooltipDiagLines<16 && tooltipDiagEdges.insert(key).second;
    if (expired || now-tooltipDiagLast>=1000 || (edge && tooltipDiagLines<16)) {
        if (tooltipDiagLines<60-TooltipStyleMaxLines || expired) { // reserve armed/END and style samples within 64 lines
            logger().info("[tooltip-diag] elapsedMs={} phase={} id/control={} owner={} shift={} queueShift={} asyncShift={} generate={} render={} font={} update={} slotUpdate={} updateHook={} thread={}{}",
                now-tooltipDiagStart,phase,id,owner,shift,
                ((GetKeyState(VK_LSHIFT)|GetKeyState(VK_RSHIFT))&0x8000)!=0,
                ((GetAsyncKeyState(VK_LSHIFT)|GetAsyncKeyState(VK_RSHIFT))&0x8000)!=0,
                tooltipBuildCalls,tooltipRenderCalls,tooltipFontCalls,
                tooltipUpdateCalls.load(std::memory_order_relaxed)-tooltipUpdateStart,
                tooltipSlotUpdateCalls.load(std::memory_order_relaxed)-tooltipSlotUpdateStart,tooltipUpdateHook.load(),
                GetCurrentThreadId(),expired ? " END" : "");
            ++tooltipDiagLines;
        }
        tooltipDiagLast=now;
    }
    if (expired) {
        logger().info("[tooltip] hooks update={} calls={} windowCalls={} slotUpdateCalls={} code={} phase=end",
            tooltipUpdateHook.load(),tooltipUpdateCalls.load(),tooltipUpdateCalls.load()-tooltipUpdateStart,
            tooltipSlotUpdateCalls.load()-tooltipSlotUpdateStart,tooltipUpdateHookCode);
        tooltipDiagUntil=0;
        tooltipStyleRemaining=0;
        tooltipStyleItems.clear();
    }
}
std::atomic<bool> nativeAttachmentTooltip{false};
std::set<std::string> iconScreens;
std::set<std::string> iconDiagnostics;
model::CursorIconDiagnostics cursorDiagnostics; // cacheMutex protects diagnostic quotas
// No controller/ItemStack/native ownership retained. The renderer address is
// only a lookup key; every update replaces it, render validates owner + world.
std::map<InventoryItemRenderer const*,pack::SlotIconBinding> slotIdentities;
std::map<std::string,uint64_t> iconDrawCounts;
std::map<std::string,std::string> tooltipIcons;
struct CachedAttachmentTooltip {
    pack::ResourceId id;
    pack::AttachmentTooltipVariants variants;
    pack::AttachmentRichTooltip attachment;
    uint64_t lastUsed;
};
constexpr size_t AttachmentTooltipKeyLimit=4096;
std::map<std::string,std::shared_ptr<CachedAttachmentTooltip>> attachmentTooltips;
std::map<pack::ResourceId,std::shared_ptr<CachedAttachmentTooltip>> attachmentTooltipsById;
std::map<pack::ResourceId,std::vector<pack::SupportedGunIcon>> supportedGunIconsCache;
uint64_t attachmentTooltipUse=0; // cacheMutex
uint64_t tooltipWorld=0;
void clearTooltipCaches() { // cacheMutex held by caller
    tooltipIcons.clear();
    attachmentTooltips.clear();
    attachmentTooltipsById.clear();
    supportedGunIconsCache.clear();
}
std::shared_ptr<CachedAttachmentTooltip> storeAttachmentTooltipLocked(uint64_t generation,uint64_t packGeneration,
    std::optional<pack::ResourceId> const& id,pack::AttachmentTooltipVariants variants,pack::AttachmentRichTooltip attachment) {
    if (tooltipWorld!=generation || tooltipPackGeneration!=packGeneration) clearTooltipCaches();
    tooltipWorld=generation; tooltipPackGeneration=packGeneration;
    auto entry=std::make_shared<CachedAttachmentTooltip>(CachedAttachmentTooltip{
        id.value_or(pack::ResourceId{}),std::move(variants),std::move(attachment),++attachmentTooltipUse});
    attachmentTooltips.insert_or_assign(entry->variants.collapsed,entry);
    attachmentTooltips.insert_or_assign(entry->variants.expanded,entry);
    if (id && !id->ns.empty() && !id->path.empty()) attachmentTooltipsById.insert_or_assign(*id,entry);
    // A cached native tooltip can survive generation for other slots. Evict
    // the oldest pair together so a recent hover keeps both Shift lookup keys.
    while (attachmentTooltips.size()>AttachmentTooltipKeyLimit) {
        auto oldest=std::min_element(attachmentTooltips.begin(),attachmentTooltips.end(),[](auto const& a,auto const& b) {
            return a.second->lastUsed<b.second->lastUsed;
        })->second;
        std::erase_if(attachmentTooltips,[&](auto const& item) { return item.second==oldest; });
        std::erase_if(attachmentTooltipsById,[&](auto const& item) { return item.second==oldest; });
    }
    return entry;
}
thread_local bool tooltipRendering=false;
struct TooltipImage { float x,y; std::string path; };
thread_local std::optional<TooltipImage> tooltipImage;

struct TooltipStyleTicket {
    uint64_t window,world;
    TooltipStyleKind kind;
    bool shift;
};

unsigned tooltipStyleBit(TooltipStyleTicket const& ticket) {
    return ticket.kind>=TooltipStyleKind::Inventory && ticket.shift ? 2 : 1;
}

std::optional<TooltipStyleTicket> tooltipStyleTicket(TooltipStyleKind kind,bool shift,std::string_view text={}) {
    if (!tooltipStyleActive()) return std::nullopt;
    auto const generation=shooter::worldToken();
    std::lock_guard lock(tooltipDiagMutex);
    if (!generation || !tooltipStyleActive()) return std::nullopt;
    if (kind==TooltipStyleKind::Other && tooltipStyleWorld==generation && text.size()<=TooltipStyleMaxTextBytes) {
        auto it=tooltipStyleItems.find(text);
        if (it!=tooltipStyleItems.end()) {
            switch (it->second) {
            case pack::ItemKind::Gun: kind=TooltipStyleKind::Gun; break;
            case pack::ItemKind::Ammo: kind=TooltipStyleKind::Ammo; break;
            case pack::ItemKind::Attachment: kind=TooltipStyleKind::NativeAttachment; break;
            }
        }
    }
    TooltipStyleTicket const ticket{tooltipStyleWindow,generation,kind,shift};
    if (tooltipStyleSamples[static_cast<size_t>(kind)] & tooltipStyleBit(ticket)) return std::nullopt;
    return ticket;
}

void logTooltipStyle(TooltipStyleTicket const& ticket,std::string geometry,std::string details={}) {
    std::lock_guard lock(tooltipDiagMutex);
    if (ticket.window!=tooltipStyleWindow || ticket.world!=shooter::worldToken() || !tooltipStyleActive()) return;
    auto& samples=tooltipStyleSamples[static_cast<size_t>(ticket.kind)];
    auto const bit=tooltipStyleBit(ticket);
    if (samples & bit) return;
    samples|=bit;
    tooltipStyleRemaining.fetch_sub(details.empty() ? 1 : 2,std::memory_order_relaxed);
    auto const source=TooltipStyleNames[static_cast<size_t>(ticket.kind)];
    logger().info("[tooltip-style] world={} source={} shift={} {}",ticket.world,source,ticket.shift,geometry);
    if (!details.empty()) logger().info("[tooltip-style] world={} source={} shift={} {}",ticket.world,source,ticket.shift,details);
}

struct TooltipStyleFontDraw {
    size_t bytes;
    std::array<unsigned char,16> prefix;
    float x,y;
    mce::Color color,reset,dark;
    bool shadow,darken;
    float padding,wrapHeight,fontScale;
    std::optional<int> widthAtOne;
};

struct TooltipStyleFontSample {
    std::array<TooltipStyleFontDraw,2> draws{};
    size_t count=0;
};

thread_local TooltipStyleFontSample* tooltipStyleFontSample=nullptr;
struct TooltipStyleFontScope {
    TooltipStyleFontSample* previous;
    explicit TooltipStyleFontScope(TooltipStyleFontSample* sample) : previous(tooltipStyleFontSample) { tooltipStyleFontSample=sample; }
    ~TooltipStyleFontScope() { tooltipStyleFontSample=previous; }
};

std::string tooltipStyleColor(mce::Color color) { return fmt::format("({},{},{},{})",color.r,color.g,color.b,color.a); }

std::string tooltipStyleFontDetails(TooltipStyleFontSample const& font) {
    fmt::memory_buffer result;
    fmt::format_to(std::back_inserter(result),"fontDrawsCaptured={}",font.count);
    for (size_t i=0;i<font.count;++i) {
        auto const& line=font.draws[i];
        fmt::format_to(std::back_inserter(result)," draw{}={{bytes={} prefixHex=",i,line.bytes);
        for (size_t j=0;j<std::min(line.bytes,line.prefix.size());++j)
            fmt::format_to(std::back_inserter(result),"{:02x}",line.prefix[j]);
        fmt::format_to(std::back_inserter(result)," xy=({},{}) rgba={} reset={} dark={} shadow={} darken={} padding={} wrapHeight={} fontScale={} widthAtOne={}}}",
            line.x,line.y,tooltipStyleColor(line.color),tooltipStyleColor(line.reset),tooltipStyleColor(line.dark),line.shadow,line.darken,
            line.padding,line.wrapHeight,line.fontScale,line.widthAtOne ? std::to_string(*line.widthAtOne) : "unavailable");
    }
    return fmt::to_string(result);
}

size_t tooltipStyleLineCount(std::string_view text) {
    return text.empty() ? 0 : 1+static_cast<size_t>(std::count(text.begin(),text.end(),'\n'));
}

std::string tooltipStyleLayer(NinePatchLayer const* layer) {
    if (!layer) return "layer=absent";
    auto const& desc=layer->desc.get();
    auto const& texture=layer->texture.get();
    auto const& location=texture.mResourceLocationPtr;
    auto const& data=texture.mClientTexture;
    auto const* image=data ? &data->mTextureDescription.get() : nullptr;
    std::string_view path;
    if (location) path=static_cast<std::string const&>(location->mPath.get());
    fmt::memory_buffer result;
    fmt::format_to(std::back_inserter(result),"layer=present layerWH=({},{}) excluded={} resource={:?} fs={} textureData={} textureWH=({},{}) imageWH=({},{}) bordersWENS=({},{},{},{}) u=({},{},{},{}) v=({},{},{},{})",
        layer->w,layer->h,layer->excluded,path.substr(0,256),location ? static_cast<int>(location->mFileSystem) : -1,
        static_cast<bool>(data),image ? image->mWidth : 0,image ? image->mHeight : 0,
        desc.imgW,desc.imgH,desc.w,desc.e,desc.n,desc.s,desc.u0,desc.u1,desc.u2,desc.u3,desc.v0,desc.v1,desc.v2,desc.v3);
    if (std::isfinite(layer->w) && std::isfinite(layer->h) && layer->w>0 && layer->h>0) {
        for (size_t i=0;i<std::size(layer->quads);++i) {
            auto const& quad=layer->quads[i].get();
            fmt::format_to(std::back_inserter(result)," q{}=({},{},{},{}|{},{},{},{})",i,
                quad.x0,quad.y0,quad.x1,quad.y1,quad.u0,quad.v0,quad.u1,quad.v1);
        }
    }
    return fmt::to_string(result);
}

void logNativeTooltipStyle(TooltipStyleTicket const& ticket,HoverTextRenderer const& renderer,UIControl const& owner,
    IClientInstance& client,int pass,TooltipStyleFontSample const& font) {
    auto const& content=renderer.mContent.get();
    auto const& formatted=renderer.mFormattedContent.get();
    if (content.empty() || !(owner.mAlpha>0)) return;
    auto const box=renderer.mBoxDimensions.get();
    if (!font.count && !(std::isfinite(box.x) && std::isfinite(box.y) && box.x>0 && box.y>0)) return;
    auto const cursor=renderer.mCursorPosition.get(),offset=renderer.mOffset.get();
    auto const gui=client.getGuiData();
    auto const viewport=gui->mScreenSizeData->clientUIScreenSize.get();
    logTooltipStyle(ticket,fmt::format("control={:?} pass={} alpha={} viewport=({},{}) guiScale={} maxWidth={} cursor=({},{}) rendererOffset=({},{}) rendererBox=({},{}) contentBytes={} contentLines={} formattedBytes={} formattedLines={} {}",
        std::string_view(owner.mName.get()).substr(0,128),pass,owner.mAlpha,viewport.x,viewport.y,gui->mGuiScale,
        renderer.mMaxWidth,cursor.x,cursor.y,offset.x,offset.y,box.x,box.y,content.size(),tooltipStyleLineCount(content),
        formatted.size(),tooltipStyleLineCount(formatted),tooltipStyleLayer(renderer.mLayer.get())),tooltipStyleFontDetails(font));
}

void logSelfDrawnTooltipStyle(TooltipStyleTicket const& ticket,IClientInstance& client,std::string_view id,glm::vec2 cursor,
    glm::vec2 viewport,tip::BoxLayout const& box,float wrapHeight,float alpha,size_t lines,
    std::string_view styleSource,std::string_view resource) {
    auto const gui=client.getGuiData();
    logTooltipStyle(ticket,fmt::format("id={:?} viewport=({},{}) guiScale={} cursor=({},{}) boxXYWH=({},{},{},{}) boxOffset=({},{}) textXYWH=({},{},{},{}) lines={} inset={} wrapHeight={} lineAdvance={} scale={} alpha={} flippedLeft={} styleSource={} resource={:?}",
        id.substr(0,128),viewport.x,viewport.y,gui->mGuiScale,cursor.x,cursor.y,box.boxX,box.boxY,box.boxW,box.boxH,
        box.boxX-cursor.x,box.boxY-cursor.y,box.textX,box.textY,box.textW,box.textH,lines,tip::PadLeft*box.scale,
        wrapHeight,box.lineStep,box.scale,alpha,box.flippedLeft,styleSource,resource.substr(0,256)));
}

class HitHandler final : public ll::network::PacketHandlerBase<HitHandler,net::HitFeedbackPacket> {
public:
    void handlePacket(NetworkIdentifier const&,NetEventCallback&,ll::network::PacketSide,net::HitFeedbackPacket const& packet) const {
        auto generation=shooter::worldToken(); if (!enabled || !generation) return;
        auto gun=pack::ResourceId::parse(packet.gunId); if (!gun) return;
        {
            std::lock_guard lock(queueMutex);
            if (generation!=shooter::worldToken() || pending.size()>=128) return;
            pending.push_back({generation,nowMs(),*gun,packet.headshot,packet.kill});
        }
        ll::thread::ClientThreadExecutor::getDefault().execute([generation,gun=*gun,head=packet.headshot,kill=packet.kill] {
            if (enabled && generation==shooter::worldToken()) sound::playGunSound(gun,kill ? "kill" : head ? "head_hit" : "flesh_hit",1,1);
        });
    }
};

void releaseTextures() {
    auto owner=textureOwner.lock();
    for (auto& [id,image]:images) {
        image.pointer.reset();
        if (owner && image.location) owner->unloadTexture(*image.location,false);
    }
    images.clear(); textureOwner.reset(); resourceKey.reset(); iconScreens.clear(); iconDiagnostics.clear();
    loggedGuiIcon=false;
}
Texture* texture(mce::TextureGroup& group,std::string const& path,unsigned* uploadBudget=nullptr) {
    if (auto it=images.find(path);it!=images.end()) return it->second.failed ? nullptr : &it->second;
    if (uploadBudget) {
        if (!*uploadBudget) return nullptr;
        --*uploadBudget;
    }
    auto& result=images.try_emplace(path).first->second;
    result.failed=true;
    auto bytes=TaczMod::getInstance().gunPacks().readFile(path,pack::ResourceLookup::Direct);
    if (!bytes) { logger().warn("[hud] missing image {}; skipped",path); return nullptr; }
    if (bytes->size()>static_cast<size_t>(std::numeric_limits<int>::max())) return nullptr;
    int w=0,h=0,n=0;
    auto pixels=stbi_load_from_memory(reinterpret_cast<stbi_uc const*>(bytes->data()),static_cast<int>(bytes->size()),&w,&h,&n,4);
    if (!pixels) { logger().warn("[hud] invalid PNG {}; skipped",path); return nullptr; }
    std::unique_ptr<stbi_uc,decltype(&stbi_image_free)> owned(pixels,stbi_image_free);
    if (w<1 || h<1 || w>8192 || h>8192) return nullptr;
    mce::Image image(static_cast<uint32>(w),static_cast<uint32>(h),mce::ImageFormat::RGBA8Unorm,mce::ImageUsage::SRGB);
    image.mAlphaUsage=mce::AlphaUsage::Transparent;
    image.setRawImage(mce::Blob(pixels,size_t(w)*h*4));
    auto name="tacz/ui/"+std::to_string(world)+"/"+std::to_string(++serial);
    result.location=std::make_unique<ResourceLocation>(Core::PathView(name),ResourceFileSystem::Raw);
    auto& uploaded=group.uploadTexture(*result.location,cg::ImageBuffer(std::move(image)));
    result.pointer.emplace(uploaded,*result.location,cg::TextureSetLayerType::Color);
    auto const* uploadedData=result.pointer->mClientTexture.get();
    if (!uploadedData || !uploadedData->mClientTexture.get() || uploadedData->mIsMissingTexture==IsMissingTexture::Yes) {
        result.pointer.reset();
        logger().warn("[hud] uploaded texture missing {}; skipped",path);
        return nullptr;
    }
    result.failed=false;
    if (loggedTextureUploads<TextureUploadLogLimit) {
        ++loggedTextureUploads;
        logger().info("[ui-texture] uploaded path={} size={}x{} world={}",path,w,h,world);
    }
    return &result;
}
Texture* texture(MinecraftUIRenderContext& context,std::string const& path,unsigned* uploadBudget=nullptr) {
    return texture(*context.mTextureGroup,path,uploadBudget);
}
mce::TexturePtr const* iconTexture(mce::TextureGroup& group,std::string const& path) {
    auto const* icon=texture(group,path);
    auto const* data=icon && icon->pointer ? icon->pointer->mClientTexture.get() : nullptr;
    return data && data->mClientTexture.get() && data->mIsMissingTexture!=IsMissingTexture::Yes ? &*icon->pointer : nullptr;
}
bool image(MinecraftUIRenderContext& context,std::string const& path,glm::vec2 pos,glm::vec2 size,
    mce::Color color=White,float alpha=1,glm::vec2 uv={0,0},glm::vec2 span={1,1}) {
    auto const* icon=iconTexture(*context.mTextureGroup,path); if (!icon) return false;
    auto const* data=icon->mClientTexture.get();
    context.drawImage(*data->mClientTexture,pos,size,uv,span,false);
    context.flushImages(color,alpha,HashedString{"ui_textured_and_glcolor"});
    return true;
}
void text(MinecraftUIRenderContext& context,Font& font,std::string value,glm::vec2 pos,float scale,mce::Color color,bool shadow=false) {
    TextMeasureData const measure{scale,0,shadow,false,false,ui::TextAlignment::Left};
    CaretMeasureData const caret{-1,false};
    context.drawText(font,RectangleArea{pos.x,pos.x+180,pos.y,pos.y+16*scale},std::move(value),color,1,ui::TextAlignment::Left,measure,caret);
}
std::shared_ptr<Font> bitmapFont(FontRepository const& repo) {
    auto const& originals=repo.mOriginalMinecraftFonts.get();
    if (auto it=originals.find(repo.mDefaultFontId);it!=originals.end() && it->second) return it->second;
    // A handle retains its original/default font even when getFont() resolves a
    // modern UI font override. Do not alter repository-wide font preferences.
    return repo.mFontHandle->mDefaultFont;
}
mce::Color rgb(uint32_t value) {
    return {float((value>>16)&255)/255.f,float((value>>8)&255)/255.f,float(value&255)/255.f,1.f};
}
void configure() {
    try {
        auto path=TaczMod::getInstance().getSelf().getModDir()/"config"/"hud.json";
        nlohmann::json config=nlohmann::json::object();
        if (std::ifstream input{path};input) config=nlohmann::json::parse(input);
        crosshair=model::hud::crosshairType(config.value("crosshair_type",std::string("dot_1")));
        config["crosshair_type"]=crosshair;
        std::filesystem::create_directories(path.parent_path());
        std::ofstream out{path}; out<<config.dump(2)<<'\n';
    } catch (std::exception const& e) { logger().warn("[hud] config unavailable: {}; using dot_1",e.what()); crosshair="dot_1"; }
}
model::RenderResourceKey makeRenderResourceKey(IClientInstance& client,ScreenContext& screenContext,
    mce::TextureGroup const* group,uint64_t generation) {
    auto buffers=screenContext.tessellator.mBufferResourceService.lock();
    auto* builder=renderDragonFrameBuilder();
    int lighting=builder && builder->isRayTracingEnabled() ? 1 : builder && builder->isDeferredEnabled() ? 2 : 0;
    return {generation,reinterpret_cast<uintptr_t>(&client),reinterpret_cast<uintptr_t>(group),
        reinterpret_cast<uintptr_t>(buffers.get()),reinterpret_cast<uintptr_t>(builder),lighting};
}
model::RenderResourceKey makeRenderResourceKey(MinecraftUIRenderContext& context,uint64_t generation) {
    return makeRenderResourceKey(context.mClient,context.mScreenContext,context.mTextureGroup.get(),generation);
}
bool bindImages(IClientInstance& client,ScreenContext& screen,std::shared_ptr<mce::TextureGroup> const& group) { // cacheMutex held by caller
    auto generation=shooter::worldToken(); if (!generation || !enabled) return false;
    if (!group || !shooter::ownsClient(&client)) return false;
    auto const key=makeRenderResourceKey(client,screen,group.get(),generation);
    if (!enabled || generation!=shooter::worldToken()) return false;
    if (!key.ready()) { releaseTextures(); return false; }
    auto packGeneration=TaczMod::getInstance().gunPacks().generation();
    if (!resourceKey || *resourceKey!=key || boundPackGeneration!=packGeneration) {
        releaseTextures();
        if (boundPackGeneration && boundPackGeneration!=packGeneration) {
            clearTooltipCaches();
            tooltipPackGeneration=0;
            tooltipImage.reset();
            slotIdentities.clear();
        }
        if (world!=generation) {
            marker={};
            loggedTextureUploads=0;
            tooltipUploadFrame.reset();
        }
        world=generation; clientOwner=key.client; resourceKey=key; textureOwner=group;
        boundPackGeneration=packGeneration;
        countAt=-1; ammoGun.clear(); warned=false;
        logger().info("[hud] bind world={} client={} textureGroup={} lighting={} packGen={}",world,clientOwner,key.textures,key.lighting,boundPackGeneration);
    }
    return true;
}
bool bindImages(MinecraftUIRenderContext& context) {
    return bindImages(context.mClient,context.mScreenContext,context.mTextureGroup);
}

tip::SliceStyle tooltipSlice(NinePatchLayer const& layer) {
    auto const& desc=layer.desc.get();
    return {desc.w,desc.e,desc.n,desc.s,{desc.u0,desc.u1,desc.u2,desc.u3},{desc.v0,desc.v1,desc.v2,desc.v3},
        static_cast<std::uint32_t>(layer.excluded)};
}

void captureTooltipBackground(MinecraftUIRenderContext& context,NinePatchLayer const& layer,uint64_t generation) {
    auto const& location=layer.texture->mResourceLocationPtr;
    if (!location) return;
    auto const& path=static_cast<std::string const&>(location->mPath.get());
    auto const slice=tooltipSlice(layer);
    if (path.empty() || !slice.valid()) return;

    auto const key=makeRenderResourceKey(context,generation);
    std::lock_guard lock(cacheMutex);
    if (!enabled || generation!=shooter::worldToken()) return;
    if (!tooltipBackground || tooltipBackground->key!=key || tooltipBackground->background.resourcePath!=path
        || tooltipBackground->background.fs!=location->mFileSystem || tooltipBackground->background.slice!=slice) {
        tooltipBackground=CachedTooltipBackground{key,{path,location->mFileSystem,slice,true}};
    }
}

TooltipBackground activeTooltipBackground(MinecraftUIRenderContext& context) {
    auto const generation=shooter::worldToken();
    IClientInstance& client=context.mClient;
    if (!enabled || !generation || !shooter::ownsClient(&client)) return {};
    auto const key=makeRenderResourceKey(context,generation);
    std::lock_guard lock(cacheMutex);
    if (!enabled || generation!=shooter::worldToken()) return {};
    if (tooltipBackground && tooltipBackground->key!=key) tooltipBackground.reset();
    return tooltipBackground ? tooltipBackground->background : TooltipBackground{};
}

mce::TexturePtr const* matchingTooltipTexture(NinePatchLayer const* layer,TooltipBackground const& style) {
    if (!layer) return nullptr;
    auto const& texture=layer->texture.get();
    auto const& location=texture.mResourceLocationPtr;
    if (location && location->mFileSystem==style.fs && tooltipSlice(*layer)==style.slice
        && static_cast<std::string const&>(location->mPath.get())==style.resourcePath) return &texture;
    return nullptr;
}

bool drawTooltipTexture(MinecraftUIRenderContext& context,tip::NineSliceBatch const& quads,
    mce::TexturePtr const& texture,float alpha) {
    auto const& data=texture.mClientTexture;
    if (!data || !data->mClientTexture.get() || data->mIsMissingTexture==IsMissingTexture::Yes) return false;
    auto const& clientTex=data->mClientTexture.get();
    for (size_t i=0;i<quads.count;++i) {
        auto const& q=quads.quads[i];
        context.drawImage(clientTex,{q.x,q.y},{q.w,q.h},{q.u,q.v},{q.du,q.dv},false);
    }
    context.flushImages(White,alpha,HashedString{"ui_textured_and_glcolor"});
    return true;
}

void drawTooltipRectangle(MinecraftUIRenderContext& context,tip::BoxLayout const& box,float alpha) {
    float const x=box.boxX,y=box.boxY,right=x+box.boxW,bottom=y+box.boxH;
    float const inset=box.scale,borderEdge=2.f*inset;
    context.fillRectangle(RectangleArea{x,right,y,bottom},mce::Color{.06f,.02f,.09f,.95f},alpha);
    mce::Color const border{.31f,0.f,1.f,.55f};
    context.fillRectangle(RectangleArea{x+inset,right-inset,y+inset,y+borderEdge},border,alpha);
    context.fillRectangle(RectangleArea{x+inset,right-inset,bottom-borderEdge,bottom-inset},border,alpha);
    context.fillRectangle(RectangleArea{x+inset,x+borderEdge,y+borderEdge,bottom-borderEdge},border,alpha);
    context.fillRectangle(RectangleArea{right-borderEdge,right-inset,y+borderEdge,bottom-borderEdge},border,alpha);
    context.flushImages(White,alpha,HashedString{"ui_fillColor"});
}

void drawSupportedGuns(MinecraftUIRenderContext& context,pack::AttachmentRichTooltip const& attachment,
    tip::AttachmentGridLayout const& grid,tip::BoxLayout const& box,float alpha) {
    float const bannerY=box.textY+grid.bannerY*box.scale;
    context.fillRectangle(RectangleArea{box.textX,box.textX+box.textW,bannerY,bannerY+tip::SupportBannerHeight*box.scale},
        rgb(0x00B0FF),alpha*(0x8F/255.f));

    std::lock_guard lock(cacheMutex);
    bool const bound=!attachment.supportedGuns.empty() && bindImages(context);
    if (bound) {
        // Inventory and refit can render in multiple UI passes of one game frame.
        IClientInstance& client=context.mClient;
        auto const frame=client.getGameRenderer().mLastFrameTime.get();
        if (tooltipUploadFrame!=frame) {
            tooltipUploadFrame=frame;
            tooltipUploadsRemaining=TooltipUploadsPerFrame;
        }
    }

    struct IconDraw { mce::ClientTexture const* texture; glm::vec2 position; };
    std::vector<IconDraw> icons;
    icons.reserve(attachment.supportedGuns.size());
    float const size=tip::SupportedGunIconSize*box.scale;
    for (size_t i=0;i<attachment.supportedGuns.size();++i) {
        float const x=box.textX+tip::SupportInset*box.scale+(i%tip::SupportedGunColumns)*size;
        float const y=box.textY+(grid.iconsY+(i/tip::SupportedGunColumns)*tip::SupportedGunRowPitch)*box.scale;
        auto const& path=attachment.supportedGuns[i].icon;
        Texture* icon=nullptr;
        if (bound && path && !path->empty()) {
            try { icon=texture(context,*path,&tooltipUploadsRemaining); }
            catch (std::exception const& e) {
                if (!warned.exchange(true)) logger().warn("[hud] tooltip icon failed: {}",e.what());
            }
        }
        auto const data=icon && icon->pointer ? icon->pointer->mClientTexture.get() : nullptr;
        if (data && data->mClientTexture.get() && data->mIsMissingTexture!=IsMissingTexture::Yes)
            icons.push_back({&data->mClientTexture.get(),{x,y}});
        else
            context.fillRectangle(RectangleArea{x,x+size,y,y+size},rgb(0xA9C7DC),alpha*.16f);
    }
    context.flushImages(White,1,HashedString{"ui_fillColor"});
    for (size_t i=0;i<icons.size();++i) {
        context.drawImage(*icons[i].texture,icons[i].position,{size,size},{0,0},{1,1},false);
        if (i+1==icons.size() || icons[i+1].texture!=icons[i].texture)
            context.flushImages(White,alpha,HashedString{"ui_textured_and_glcolor"});
    }
}
using SlotRender=void (InventoryItemRenderer::*)(MinecraftUIRenderContext&,IClientInstance&,UIControl&,int);
static_assert(std::is_same_v<decltype(&InventoryItemRenderer::$render),SlotRender>);
using SlotUpdate=bool (InventoryItemRenderer::*)(IClientInstance&,UIControl&,UIScene const&);
using CollectionVisitor=brstd::function_ref<void(std::string const&,int)>;
static_assert(sizeof(CollectionVisitor)==16 && !std::is_empty_v<CollectionVisitor>);
static_assert(std::is_same_v<decltype(&InventoryItemRenderer::$update),SlotUpdate>);
static_assert(std::is_same_v<decltype(&UIControl::findAllCollectionIndices),void (UIControl::*)(CollectionVisitor)>);
static_assert(std::is_same_v<decltype(&UIControl::findCollectionIndex),int (UIControl::*)(std::string const&) const>);
static_assert(std::is_same_v<decltype(&ContainerScreenController::_getVisualItemStack),ItemStackBase const& (ContainerScreenController::*)(std::string const&,int) const>);
static_assert(std::is_same_v<decltype(&ContainerScreenController::mCursorSlotData),SlotData const& (*)()>);
std::optional<pack::ItemIdentity> slotIdentity(InventoryItemRenderer const* renderer,UIControl const* owner=nullptr) {
    std::lock_guard lock(cacheMutex);
    auto it=slotIdentities.find(renderer);
    if (it==slotIdentities.end() || !it->second.matches(shooter::worldToken(),reinterpret_cast<uintptr_t>(owner),renderer->mItemInstance->getId(),renderer->mItemInstance->getAuxValue())) return std::nullopt;
    return it->second.identity;
}
bool refreshSlotIdentity(InventoryItemRenderer& renderer,IClientInstance& client,UIControl& owner,UIScene const& scene) {
    auto generation=shooter::worldToken();
    if (!enabled || !generation || !shooter::ownsClient(&client)) return false;
    pack::SlotIdentitySelection selection;
    std::string sourceCollection,sourceType;
    int sourceIndex=-1,sourceId=0;
    auto const& visual=renderer.mItemInstance.get();
    auto view=scene.mScreenView.get();
    auto controller=view ? view->mController.get() : nullptr;
    auto containers=controller && controller->_isContainerScreen() ? static_cast<ContainerScreenController*>(controller) : nullptr;
    // The renderer's control can be below the grid item carrying collection
    // indices. Only walk ancestors, never children/siblings or a hovered slot.
    std::vector<std::vector<pack::SlotCollectionIndex>> levels;
    std::vector<UIControl const*> seen;
    std::shared_ptr<UIControl> ancestor;
    auto current=&owner;
    bool cursorIcon=false;
    for (int depth=0;current && depth<32;++depth) {
        if (std::find(seen.begin(),seen.end(),current)!=seen.end()) break;
        seen.push_back(current);
        cursorIcon=cursorIcon || model::cursorIconControl(current->mName.get());
        std::vector<pack::SlotCollectionIndex> indices;
        // The SDK function_ref callback's int is pointer-like in 26.51. Never
        // use it as an index. String names match the native UI bindings; validate
        // their contents and query the plain, separately checked scalar getter.
        auto collect=[&](std::string const& collection,int) {
            if (!pack::validSlotCollectionIndex(collection,0)) return;
            int index=current->findCollectionIndex(collection);
            if (std::none_of(indices.begin(),indices.end(),[&](auto const& slot){return slot.collection==collection;}))
                indices.push_back({collection,index});
        };
        current->findAllCollectionIndices(collect);
        levels.push_back(std::move(indices));
        if (pack::nearestSlotCollectionLevel(levels)) break;
        ancestor=current->mParent.lock();
        current=ancestor.get();
    }
    auto sourceDepth=pack::nearestSlotCollectionLevel(levels);
    auto visit=[&](std::string const& collection,int index) {
        if (!pack::validSlotCollectionIndex(collection,index)) return;
        ItemStackBase const* full=nullptr;
        if (containers) full=&containers->_getVisualItemStack(collection,index);
        else if (collection=="hotbar_items" && index<9) {
            if (auto player=client.getLocalPlayer()) full=&player->getInventory().getItem(index);
        }
        if (!full || full->isNull()) return;
        auto fullIdentity=nbt::readItemIdentity(*full);
        bool matched=selection.offer(visual.getId(),visual.getAuxValue(),full->getId(),full->getAuxValue(),fullIdentity);
        if (!matched) return;
        sourceCollection=collection; sourceIndex=index; sourceType=full->getTypeName(); sourceId=full->getId();
    };
    // This is the fully defined SDK function_ref, NOT an opaque placeholder.
    // Nearest collection scope wins, even if unresolved: do not silently fall
    // through to an unrelated outer grid when this slot is empty/ambiguous.
    if (cursorIcon) {
        std::optional<pack::CursorIconSource> group,source;
        if (containers) {
            if (auto player=client.getLocalPlayer()) {
                auto const& held=player->mCursorSelectedItemGroup->mItemTemplate.get();
                if (!held.isNull()) {
                    group=pack::CursorIconSource{held.getId(),held.getAuxValue(),nbt::readItemIdentity(held)};
                    auto const& slot=ContainerScreenController::mCursorSlotData();
                    if (pack::validSlotCollectionIndex(slot.mCollectionName.get(),slot.mCollectionIndex)) {
                        auto const& full=containers->_getVisualItemStack(slot.mCollectionName.get(),slot.mCollectionIndex);
                        if (!full.isNull()) {
                            source=pack::CursorIconSource{full.getId(),full.getAuxValue(),nbt::readItemIdentity(full)};
                            sourceCollection=slot.mCollectionName.get(); sourceIndex=slot.mCollectionIndex;
                            sourceType=full.getTypeName(); sourceId=full.getId();
                        }
                    }
                }
            }
        }
        auto cursorIdentity=pack::cursorIconIdentity(cursorIcon,bool(containers),visual.getId(),visual.getAuxValue(),group,source);
        if (cursorIdentity) selection.offer(visual.getId(),visual.getAuxValue(),source->id,source->aux,cursorIdentity);
        auto describe=[](std::optional<pack::CursorIconSource> const& item) {
            if (!item) return std::string("empty");
            return std::to_string(item->id)+":"+std::to_string(item->aux)+":"
                +(item->identity ? std::to_string(int(item->identity->kind))+":"+item->identity->id.toString() : "none");
        };
        std::lock_guard lock(cacheMutex);
        auto key=client.getScreenName()+":"+std::to_string(visual.getId())+":"+std::to_string(visual.getAuxValue())
            +":"+std::to_string(bool(containers))+":"+describe(group)+":"+describe(source);
        if (cursorDiagnostics.take(generation,key))
            logger().info("[item-icons] cursor resolve screen={} controller={} visual={}:{} group={}:{} source={}:{} identity={}",
                client.getScreenName(),bool(containers),visual.getId(),visual.getAuxValue(),group ? group->id : 0,group ? group->aux : 0,
                source ? source->id : 0,source ? source->aux : 0,cursorIdentity ? cursorIdentity->id.toString() : "rejected");
    } else if (sourceDepth) for (auto const& slot:levels[*sourceDepth]) visit(slot.collection,slot.index);
    auto identity=selection.identity; // ambiguity fails closed; never use a neighbour's gun
    auto previous=slotIdentity(&renderer,&owner);
    {
        std::lock_guard lock(cacheMutex);
        if (slotIdentities.size()>8192) slotIdentities.clear();
        slotIdentities[&renderer]={generation,reinterpret_cast<uintptr_t>(&owner),visual.getId(),visual.getAuxValue(),identity};
        auto key="source:"+client.getScreenName()+":"+sourceCollection+":"+std::to_string(sourceIndex)+":"+(identity ? identity->id.toString() : "none");
        if (!cursorIcon && identity && iconDiagnostics.insert(key).second)
            logger().info("[item-icons] source screen={} collection={}[{}] type={} runtimeId={} renderItemId={} copyId={} copyNBT={} copyIdentity={} fullIdentity={}",
                client.getScreenName(),sourceCollection,sourceIndex,sourceType,sourceId,renderer.mItemId,visual.getId(),bool(visual.mUserData),
                nbt::readItemIdentity(visual).has_value(),identity->id.toString());
    }
    return previous!=identity;
}
bool slotTextureReady(std::string const& path,bool allowUpload) { // cacheMutex held by caller
    auto const packGeneration=TaczMod::getInstance().gunPacks().generation();
    if (boundPackGeneration && boundPackGeneration!=packGeneration) {
        auto bytes=TaczMod::getInstance().gunPacks().readFile(path,pack::ResourceLookup::Direct);
        int w=0,h=0,n=0;
        return bytes && bytes->size()<=static_cast<size_t>(std::numeric_limits<int>::max())
            && stbi_info_from_memory(reinterpret_cast<stbi_uc const*>(bytes->data()),static_cast<int>(bytes->size()),&w,&h,&n)!=0
            && w>=1 && h>=1 && w<=8192 && h<=8192;
    }
    if (auto it=images.find(path);it!=images.end()) {
        if (it->second.failed) return false;
        auto const* data=it->second.pointer ? it->second.pointer->mClientTexture.get() : nullptr;
        return data && data->mClientTexture.get() && data->mIsMissingTexture!=IsMissingTexture::Yes;
    }
    if (allowUpload) {
        if (auto group=textureOwner.lock()) return iconTexture(*group,path)!=nullptr;
    }
    auto bytes=TaczMod::getInstance().gunPacks().readFile(path,pack::ResourceLookup::Direct);
    int w=0,h=0,n=0;
    bool ok=bytes && bytes->size()<=static_cast<size_t>(std::numeric_limits<int>::max())
        && stbi_info_from_memory(reinterpret_cast<stbi_uc const*>(bytes->data()),static_cast<int>(bytes->size()),&w,&h,&n)!=0
        && w>=1 && h>=1 && w<=8192 && h<=8192;
    if (!ok) {
        auto& failed=images.try_emplace(path).first->second;
        failed.failed=true;
        logger().warn("[hud] missing or invalid slot image {}; falling back to native slot",path);
    }
    return ok;
}
bool slotHasIcon(InventoryItemRenderer const* renderer,bool allowUpload=false) {
    auto identity=slotIdentity(renderer);
    if (!identity) return false;
    auto path=pack::itemIcon(TaczMod::getInstance().gunPacks(),*identity);
    if (!path || path->empty()) return false;
    std::lock_guard lock(cacheMutex);
    return slotTextureReady(*path,allowUpload);
}
using CloneSlot=std::shared_ptr<UICustomRenderer> (InventoryItemRenderer::*)() const;
static_assert(std::is_same_v<decltype(&InventoryItemRenderer::$clone),CloneSlot>);
LL_TYPE_INSTANCE_HOOK(PackSlotClone,ll::memory::HookPriority::Normal,InventoryItemRenderer,&InventoryItemRenderer::$clone,std::shared_ptr<UICustomRenderer>) {
    auto result=origin();
    if (result && enabled && shooter::worldToken()) {
        // This native override clones InventoryItemRenderer, not an arbitrary
        // renderer. Copy values only; the clone must resolve its own owner at render.
        auto clone=static_cast<InventoryItemRenderer*>(result.get());
        std::lock_guard lock(cacheMutex);
        auto it=slotIdentities.find(this);
        if (it!=slotIdentities.end() && it->second.matches(shooter::worldToken(),0,mItemInstance->getId(),mItemInstance->getAuxValue())) {
            auto binding=it->second; binding.owner=0; slotIdentities[clone]=std::move(binding);
        }
    }
    return result;
}
LL_TYPE_INSTANCE_HOOK(PackSlotUpdate,ll::memory::HookPriority::Normal,InventoryItemRenderer,&InventoryItemRenderer::$update,bool,
    IClientInstance& client,UIControl& owner,UIScene const& scene) {
    ++tooltipSlotUpdateCalls; // comparison: raw entry count, independent of item matching
    bool changed=origin(client,owner,scene);
    bool identityChanged=refreshSlotIdentity(*this,client,owner,scene);
    // A drawImage/flushImages call is immediate, not persistent mesh content.
    // Keep these custom slots dirty so native UI caching never replays an empty mesh.
    return changed || identityChanged || (enabled && shooter::worldToken() && shooter::ownsClient(&client)
        && (workbenchrender::isWorkbenchItem(mItemInstance.get()) || slotHasIcon(this)));
}
static_assert(std::is_same_v<decltype(&InventoryItemRenderer::$getNumRenderPasses),int (InventoryItemRenderer::*)() const>);
LL_TYPE_INSTANCE_HOOK(PackSlotPasses,ll::memory::HookPriority::Normal,InventoryItemRenderer,&InventoryItemRenderer::$getNumRenderPasses,int) {
    if (enabled && shooter::worldToken()
        && (workbenchrender::isWorkbenchItem(mItemInstance.get()) || slotHasIcon(this))) return 1;
    return origin();
}
static_assert(std::is_same_v<decltype(&InventoryItemRenderer::$getBatchType),UIBatchType (InventoryItemRenderer::*)() const>);
LL_TYPE_INSTANCE_HOOK(PackSlotBatch,ll::memory::HookPriority::Normal,InventoryItemRenderer,&InventoryItemRenderer::$getBatchType,UIBatchType) {
    auto native=origin();
    if (!enabled || !shooter::worldToken()) return native;
    if (workbenchrender::isWorkbenchItem(mItemInstance.get())) return UIBatchType::Default;
    auto identity=slotIdentity(this);
    {
        std::lock_guard lock(cacheMutex);
        auto key="batch-entry:"+std::to_string(mItemId)+":"+(identity ? identity->id.toString() : "none");
        if (iconDiagnostics.size()<128 && iconDiagnostics.insert(key).second)
            logger().info("[item-icons] batch-entry itemId={} count={} identity={} native={}",mItemId,mItemInstance->mCount,identity ? identity->id.toString() : "none",static_cast<int>(native));
    }
    auto path=identity ? pack::itemIcon(TaczMod::getInstance().gunPacks(),*identity) : std::nullopt;
    if (!path || path->empty()) return native;
    // Flat items normally enter an atlas SharedMesh batch. That path does not
    // call render(), and binding a standalone PNG inside it would be wrong.
    // Use the engine's uncached custom-render path only for our pack-slot items
    // whose PNG can actually load, keeping broken/missing PNGs on native sprites.
    std::lock_guard lock(cacheMutex);
    if (!slotTextureReady(*path,true)) {
        if (iconDiagnostics.insert("batch-failed:"+*path).second)
            logger().warn("[item-icons] batch fallback id={} path={} native={}",identity->id.toString(),*path,static_cast<int>(native));
        return native;
    }
    if (iconDiagnostics.insert("batch:"+identity->id.toString()).second)
        logger().info("[item-icons] batch id={} native={} selected=Default world={}",identity->id.toString(),static_cast<int>(native),shooter::worldToken());
    return UIBatchType::Default;
}
float effectiveControlAlpha(UIControl const& owner) {
    float alpha=1.f;
    std::array<UIControl const*,32> seen{};
    std::shared_ptr<UIControl> ancestor;
    auto current=&owner;
    for (size_t depth=0;current && depth<seen.size();++depth) {
        auto end=seen.begin()+depth;
        if (std::find(seen.begin(),end,current)!=end) break;
        seen[depth]=current;
        float controlAlpha=current->mAlpha;
        if (std::isfinite(controlAlpha)) alpha*=std::clamp(controlAlpha,0.f,1.f);
        ancestor=current->mParent.lock();
        current=ancestor.get();
    }
    return alpha;
}
LL_TYPE_INSTANCE_HOOK(PackSlotIcon,ll::memory::HookPriority::Normal,InventoryItemRenderer,&InventoryItemRenderer::$render,void,
    MinecraftUIRenderContext& context,IClientInstance& client,UIControl& owner,int pass) {
    // This common slot renderer serves hotbar/inventory/container slots. No
    // by-value UIItemRenderInfo, RenderMetadata or function_ref placeholder hooks.
    if (pass>0 && enabled && shooter::worldToken() && shooter::ownsClient(&client) && !mHidingIcon) {
        if (workbenchrender::isWorkbenchItem(mItemInstance.get()) || slotHasIcon(this)) return; // flat PNG has no native mesh/glint passes
    }
    if (enabled && shooter::worldToken() && shooter::ownsClient(&client)) {
        std::lock_guard lock(cacheMutex);
        auto key="render-entry:"+client.getScreenName()+":"+std::to_string(pass)+":"+std::to_string(mHidingIcon);
        if (iconDiagnostics.size()<128 && iconDiagnostics.insert(key).second)
            logger().info("[item-icons] render-entry screen={} pass={} hidden={}",client.getScreenName(),pass,mHidingIcon);
    }
    if (enabled && !pass && shooter::worldToken() && shooter::ownsClient(&client) && !mHidingIcon) {
        try {
            if (workbenchrender::isWorkbenchItem(mItemInstance.get())) {
                float alpha=effectiveControlAlpha(owner);
                if (alpha<=0.f) return;
                owner._setCachedPosition();
                auto pos=owner.mCachedPosition.get(),size=owner.mSize.get();
                if (size.x>0 && size.y>0 && workbenchrender::drawGuiIcon(context,mItemInstance.get(),pos,size,alpha)) return;
            }
            auto identity=slotIdentity(this,&owner);
            if (!identity) {
                refreshSlotIdentity(*this,client,owner,context.mCurrentScene);
                identity=slotIdentity(this,&owner);
            }
            auto path=identity ? pack::itemIcon(TaczMod::getInstance().gunPacks(),*identity) : std::nullopt;
            {
                std::lock_guard lock(cacheMutex);
                auto key="entry:"+client.getScreenName()+":"+(identity ? identity->id.toString() : "none");
                if (iconDiagnostics.size()<128 && iconDiagnostics.insert(key).second)
                    logger().info("[item-icons] entry screen={} id={} slot={}",client.getScreenName(),identity ? identity->id.toString() : "none",path.value_or("missing"));
            }
            if (path) {
                float alpha=effectiveControlAlpha(owner);
                if (alpha<=0.f) return;
                std::lock_guard lock(cacheMutex);
                if (bindImages(context)) {
                    owner._setCachedPosition();
                    auto pos=owner.mCachedPosition.get(),size=owner.mSize.get();
                    if (size.x>0 && size.y>0 && image(context,*path,pos,size,White,alpha)) {
                        if (iconScreens.insert(client.getScreenName()+":"+*path).second) logger().info("[item-icons] rendered screen={} path={} pos=({}, {}) size=({}, {})",
                            client.getScreenName(),*path,pos.x,pos.y,size.x,size.y);
                        auto count=++iconDrawCounts[client.getScreenName()+":"+*path];
                        if (count==1 || count==120 || count==1200) logger().info("[item-icons] redraw screen={} path={} draws={}",client.getScreenName(),*path,count);
                        return;
                    }
                }
                if (iconDiagnostics.insert("failed:"+client.getScreenName()+":"+*path).second)
                    logger().warn("[item-icons] paint failed screen={} path={}; native fallback",client.getScreenName(),*path);
            }
        } catch (std::exception const& e) { if (!warned.exchange(true)) logger().warn("[item-icons] {}; using native placeholder",e.what()); }
    }
    origin(context,client,owner,pass);
}
using FlyingDraw=void (*)(MinecraftUIRenderContext&,IClientInstance&,ui::FlyingItem&,float,float,float,float,int);
static_assert(std::is_same_v<decltype(&FlyingItemRenderer::_renderGuiIcon),FlyingDraw>);
// LL26.51.9 still declares an extra transparency parameter. Keep that SDK
// assertion above so an upstream correction requires review. The direct caller in
// 1.26.51.01 (RVA 0x55689c7 -> 0x5568a30) passes x in xmm3, then y/scale/int
// zOrder at caller rsp+20/+28/+30. The callee reads precisely these 7 arguments
// and supplies constant transparency=1 to renderGuiItemNew. See ITEMS-0.3.33.md.
// Cast the SDK symbol's ADDRESS only; neither detour nor trampoline may call the
// erroneous 8-argument declaration. No RVA-based installation or invented alpha.
using NativeFlyingDraw=void (*)(MinecraftUIRenderContext&,IClientInstance&,ui::FlyingItem&,float,float,float,int);
LL_TYPE_STATIC_HOOK(PackFlyingIcon,ll::memory::HookPriority::Normal,FlyingItemRenderer,
    reinterpret_cast<NativeFlyingDraw>(&FlyingItemRenderer::_renderGuiIcon),void,
    MinecraftUIRenderContext& context,IClientInstance& client,ui::FlyingItem& item,float x,float y,float scale,int zOrder) {
    auto size=model::flyingIconSize(x,y,scale);
    if (enabled && shooter::worldToken() && shooter::ownsClient(&client)) try {
        if (size && workbenchrender::isWorkbenchItem(item.item.get())
            && workbenchrender::drawGuiIcon(context,item.item.get(),{x,y},{*size,*size},1.0f)) {
            return;
        }
        auto identity=nbt::readItemIdentity(item.item.get());
        auto path=identity ? pack::itemIcon(TaczMod::getInstance().gunPacks(),*identity) : std::nullopt;
        if (path && size) {
            std::lock_guard lock(cacheMutex);
            if (bindImages(context) && image(context,*path,{x,y},{*size,*size},White,1.0f)) {
                if (iconDiagnostics.insert("flying:"+client.getScreenName()+":"+*path).second)
                    logger().info("[item-icons] flying rendered screen={} identity={} x={} y={} scale={} zOrder={}",client.getScreenName(),identity->id.toString(),x,y,scale,zOrder);
                return;
            }
        }
    } catch (std::exception const& e) { if (!warned.exchange(true)) logger().warn("[item-icons] flying fallback: {}",e.what()); }
    origin(context,client,item,x,y,scale,zOrder);
}
static_assert(std::is_same_v<decltype(&PackFlyingIcon::detour),NativeFlyingDraw>);

using GuiItemDraw=void (ItemRenderer::*)(BaseActorRenderContext&,ItemStack const&,int,float,float,bool,float,float,float,int);
using GuiItemChunkDraw=void (ItemRenderer::*)(BaseActorRenderContext&,ItemRenderChunkType,ItemStack const&,
    float,float,float,float,float,int,bool,int,std::optional<TextureUVCoordinateSet> const&);
using SharedMeshBatchHook=void (MinecraftUIRenderContext::*)(ComponentRenderBatch&);
static_assert(std::is_same_v<decltype(&ItemRenderer::renderGuiItemNew),GuiItemDraw>);
static_assert(std::is_same_v<decltype(&ItemRenderer::renderGuiItemInChunk),GuiItemChunkDraw>);
static_assert(std::is_same_v<decltype(&MinecraftUIRenderContext::$beginSharedMeshBatch),SharedMeshBatchHook>);
static_assert(std::is_same_v<decltype(&MinecraftUIRenderContext::$endSharedMeshBatch),SharedMeshBatchHook>);
// The 26.60.9 SDK declares an empty enum. Lamium submits flat atlas.items icons as chunk 2.
constexpr auto FlatItemChunk=static_cast<ItemRenderChunkType>(2);

struct DeferredGuiIcon {
    pack::ItemIdentity identity;
    std::string path;
    float x,y,scale,alpha;
    int zOrder;
};
struct GuiIconBatch {
    MinecraftUIRenderContext* context;
    ComponentRenderBatch const* nativeBatch;
    uint64_t world;
    float alpha;
    int depth;
    std::optional<model::RenderResourceKey> resources;
    std::vector<DeferredGuiIcon> icons;
};
// cacheMutex also lets world teardown clear render-thread queues from the client thread.
std::map<DWORD,std::vector<GuiIconBatch>> guiIconBatches;
std::atomic<bool> guiIconBatchReady{false};
bool guiItemHook=false,guiItemChunkHook=false,guiBatchBeginHook=false,guiBatchEndHook=false;

bool validGuiIconGeometry(float x,float y,float scale) {
    float const size=16.f*scale;
    return size>0 && std::isfinite(size) && std::isfinite(x) && std::isfinite(y)
        && std::isfinite(x+size) && std::isfinite(y+size);
}
float guiIconUnit(float value,float nanValue) {
    return std::isnan(value) ? nanValue : std::clamp(value,0.f,1.f);
}
void logGuiIconDraw(char const* path,pack::ItemIdentity const& identity,int zOrder,int batchDepth) noexcept {
    if (loggedGuiIcon) return;
    loggedGuiIcon=true;
    try {
        constexpr std::array kinds{"gun","ammo","attachment"};
        logger().info("[gui-icon] first draw path={} kind={} id={} zOrder={} depth={}",path,
            kinds[static_cast<size_t>(identity.kind)],identity.id.toString(),zOrder,batchDepth);
    } catch (...) {}
}

bool drawDirectGuiIcon(ScreenContext& screen,mce::MaterialPtr const& material,mce::TexturePtr const& texture,
    float x,float y,float scale,float alpha,float light) {
    // Use independent geometry and the caller's UI matrices. The screen tessellator can be in use by a batch.
    Tessellator quad(screen.tessellator.mBufferResourceService);
    quad.begin({},mce::PrimitiveMode::QuadList,4,false);
    quad.color(1,1,1,1);
    float const size=16.f*scale;
    quad.mNextUV[0]=glm::vec2{0,1}; quad.vertex(x,y+size,0);
    quad.mNextUV[0]=glm::vec2{1,1}; quad.vertex(x+size,y+size,0);
    quad.mNextUV[0]=glm::vec2{1,0}; quad.vertex(x+size,y,0);
    quad.mNextUV[0]=glm::vec2{0,0}; quad.vertex(x,y,0);
    auto mesh=quad.end(Tessellator::UploadMode::Buffered,"tacz gui item icon",SupplementaryFieldAutoGenerationMode::None);
    if (!mesh.isValid()) return false;

    ShaderColor& shader=screen.currentShaderColor;
    struct RestoreColor {
        ShaderColor& shader;
        mce::Color previous;
        ~RestoreColor() { shader.color=previous; shader.dirty=true; }
    } const restore{shader,shader.color};
    shader.color=mce::Color{light,light,light,alpha};
    shader.dirty=true;
    mesh.renderMesh(screen,material,texture,0,4,OffscreenCaptureDescription{},nullptr);
    return true;
}

LL_TYPE_INSTANCE_HOOK(PackGuiItem,ll::memory::HookPriority::Normal,ItemRenderer,&ItemRenderer::renderGuiItemNew,void,
    BaseActorRenderContext& context,ItemStack const& item,int frame,float x,float y,bool foil,float transparency,float light,float scale,int zOrder) {
    IClientInstance& client=context.mClientInstance;
    if (enabled && shooter::ownsClient(&client) && validGuiIconGeometry(x,y,scale)) try {
        if (workbenchrender::isWorkbenchItem(item)) {
            if (foil) return;
            if (workbenchrender::drawGuiQuad(context,item,x,y,scale,guiIconUnit(transparency,0),guiIconUnit(light,1))) return;
        }
        auto identity=nbt::readItemIdentity(item);
        auto path=identity ? pack::itemIcon(TaczMod::getInstance().gunPacks(),*identity) : std::nullopt;
        if (path) {
            std::lock_guard lock(cacheMutex);
            ScreenContext& screen=context.mScreenContext;
            auto group=client.getTextureGroup();
            if (bindImages(client,screen,group)) {
                auto const* icon=iconTexture(*group,*path);
                if (icon) {
                    mce::MaterialPtr const material(mce::RenderMaterialGroup::common(),HashedString{"ui_textured_and_glcolor"});
                    if (material.mRenderMaterialInfoPtr) {
                        if (foil) return;
                        if (drawDirectGuiIcon(screen,material,*icon,x,y,scale,guiIconUnit(transparency,0),guiIconUnit(light,1))) {
                            logGuiIconDraw("direct",*identity,zOrder,zOrder);
                            return;
                        }
                    }
                }
            }
        }
    } catch (...) {}
    origin(context,item,frame,x,y,foil,transparency,light,scale,zOrder);
}

LL_TYPE_INSTANCE_HOOK(PackGuiItemChunk,ll::memory::HookPriority::Normal,ItemRenderer,&ItemRenderer::renderGuiItemInChunk,void,
    BaseActorRenderContext& context,ItemRenderChunkType chunk,ItemStack const& item,float x,float y,float light,float alpha,
    float scale,int frame,bool allowAnimation,int zOrder,std::optional<TextureUVCoordinateSet> const& customUv) {
    if (guiIconBatchReady && enabled && chunk==FlatItemChunk && shooter::worldToken() && validGuiIconGeometry(x,y,scale)) try {
        auto identity=nbt::readItemIdentity(item);
        auto path=identity ? pack::itemIcon(TaczMod::getInstance().gunPacks(),*identity) : std::nullopt;
        if (path) {
            std::lock_guard lock(cacheMutex);
            if (auto it=guiIconBatches.find(GetCurrentThreadId());it!=guiIconBatches.end()) {
                auto& batch=it->second.back();
                auto& ui=*batch.context;
                IClientInstance& client=context.mClientInstance;
                ScreenContext& screen=context.mScreenContext;
                if (batch.world==shooter::worldToken() && &static_cast<IClientInstance&>(ui.mClient)==&client
                    && &static_cast<ScreenContext&>(ui.mScreenContext)==&screen && bindImages(ui)
                    && (!batch.resources || batch.resources==resourceKey) && iconTexture(*ui.mTextureGroup,*path)) {
                    batch.icons.push_back({std::move(*identity),std::move(*path),x,y,scale,guiIconUnit(alpha*batch.alpha,0),zOrder});
                    batch.resources=resourceKey;
                    return;
                }
            }
        }
    } catch (...) {}
    origin(context,chunk,item,x,y,light,alpha,scale,frame,allowAnimation,zOrder,customUv);
}

LL_TYPE_INSTANCE_HOOK(PackGuiBatchBegin,ll::memory::HookPriority::Normal,MinecraftUIRenderContext,
    &MinecraftUIRenderContext::$beginSharedMeshBatch,void,ComponentRenderBatch& renderBatch) {
    origin(renderBatch);
    if (!guiIconBatchReady || !enabled) return;
    try {
        std::lock_guard lock(cacheMutex);
        auto const generation=shooter::worldToken();
        IClientInstance& client=mClient;
        if (!enabled || !generation || !shooter::ownsClient(&client)) return;
        auto const& key=renderBatch.mBatchKey.get();
        auto const thread=GetCurrentThreadId();
        auto& stack=guiIconBatches[thread];
        try { stack.push_back({this,&renderBatch,generation,key.mAlpha,key.mDepth,{}, {}}); }
        catch (...) { guiIconBatches.erase(thread); }
    } catch (...) {}
}

LL_TYPE_INSTANCE_HOOK(PackGuiBatchEnd,ll::memory::HookPriority::Normal,MinecraftUIRenderContext,
    &MinecraftUIRenderContext::$endSharedMeshBatch,void,ComponentRenderBatch& renderBatch) {
    origin(renderBatch);
    if (!guiIconBatchReady || !enabled) return;
    try {
        std::lock_guard lock(cacheMutex);
        auto it=guiIconBatches.find(GetCurrentThreadId());
        if (it==guiIconBatches.end()) return;
        auto& stack=it->second;
        if (stack.back().context!=this || stack.back().nativeBatch!=&renderBatch) return;
        auto batch=std::move(stack.back());
        stack.pop_back();
        if (stack.empty()) guiIconBatches.erase(it);
        if (batch.icons.empty() || batch.world!=shooter::worldToken() || !bindImages(*this) || batch.resources!=resourceKey) return;

        // Equal z-order uses the caller's submission order, usually at the batch's depth.
        std::stable_sort(batch.icons.begin(),batch.icons.end(),[](auto const& a,auto const& b){return a.zOrder<b.zOrder;});
        for (auto const& icon:batch.icons) try {
            float const size=16.f*icon.scale;
            if (image(*this,icon.path,{icon.x,icon.y},{size,size},White,icon.alpha))
                logGuiIconDraw("batch",icon.identity,icon.zOrder,batch.depth);
        } catch (...) {}
    } catch (...) {}
}

using TooltipFontSignature=void (Font::*)(ScreenContext&,std::string_view,float,float,mce::Color const&,bool,bool,bool,mce::MaterialPtr const*,int,bool,float,mce::Color const&,mce::Color const&,float,float,OffscreenCaptureDescription const&,bool);
static_assert(std::is_same_v<decltype(&Font::$drawCached),TooltipFontSignature>);
static_assert(std::is_same_v<decltype(&HoverTextRenderer::$render),void (HoverTextRenderer::*)(MinecraftUIRenderContext&,IClientInstance&,UIControl&,int)>);
static_assert(std::is_same_v<decltype(&HoverTextRenderer::$update),bool (HoverTextRenderer::*)(IClientInstance&,UIControl&,UIScene const&)>);
// Observation only. Count before every guard/match/origin, including when the
// existing attachment renderer is using its fallback. Never mutate hover caches.
LL_TYPE_INSTANCE_HOOK(PackTooltipUpdate,ll::memory::HookPriority::Normal,HoverTextRenderer,&HoverTextRenderer::$update,bool,
    IClientInstance& client,UIControl& owner,UIScene const& scene) {
    ++tooltipUpdateCalls;
    if (tooltipDiagUntil.load(std::memory_order_relaxed))
        tooltipTrace("update-entry",owner.mName.get(),shooter::tooltipShiftHeld(),reinterpret_cast<uintptr_t>(&owner));
    return origin(client,owner,scene);
}
LL_TYPE_INSTANCE_HOOK(PackTooltipFont,ll::memory::HookPriority::Normal,Font,&Font::$drawCached,void,
    ScreenContext& screen,std::string_view str,float x,float y,mce::Color const& color,bool ignore,bool darken,bool symbol,
    mce::MaterialPtr const* material,int caret,bool shadow,float padding,mce::Color const& reset,mce::Color const& dark,
    float outline,float caretY,OffscreenCaptureDescription const& capture,bool normals) {
    if (auto* sample=tooltipStyleFontSample; sample && !str.empty() && sample->count<sample->draws.size()) {
        auto& draw=sample->draws[sample->count++];
        draw={str.size(),{},x,y,color,reset,dark,shadow,darken,padding,getWrapHeight(),getScaleFactor(),std::nullopt};
        std::copy_n(str.begin(),std::min(str.size(),draw.prefix.size()),draw.prefix.begin());
        if (str.size()<=TooltipStyleMaxTextBytes) draw.widthAtOne=getLineLength(str,1,symbol);
    }
    if (tooltipRendering && tooltipDiagUntil.load(std::memory_order_relaxed)) tooltipTrace("font","drawCached",shooter::tooltipShiftHeld());
    if (tooltipRendering && !tooltipImage && shooter::worldToken()) {
        std::lock_guard lock(cacheMutex);
        if (tooltipWorld==shooter::worldToken()) for (auto const& [text,path]:tooltipIcons) {
            auto line=pack::tooltipAmmoIconLine(str,text); if (!line) continue;
            tooltipImage=TooltipImage{x,y+static_cast<float>(*line)*(getWrapHeight()+padding),path};
            if (iconDiagnostics.insert("tooltip-spacing").second)
                logger().info("[item-tooltip] native wrapHeight={} padding={} (unchanged: background measurement must match text)",getWrapHeight(),padding);
            break;
        }
    }
    origin(screen,str,x,y,color,ignore,darken,symbol,material,caret,shadow,padding,reset,dark,outline,caretY,capture,normals);
}
LL_TYPE_INSTANCE_HOOK(PackTooltipPaint,ll::memory::HookPriority::Normal,HoverTextRenderer,&HoverTextRenderer::$render,void,
    MinecraftUIRenderContext& context,IClientInstance& client,UIControl& owner,int pass) {
    TooltipStyleFontScope isolate(nullptr);
    auto const generation=shooter::worldToken();
    if (!enabled || !generation || !shooter::ownsClient(&client)) { origin(context,client,owner,pass); return; }
    auto const* layer=mLayer.get();
    if (layer) captureTooltipBackground(context,*layer,generation);
    bool shift=shooter::tooltipShiftHeld();
    tooltipTrace("render",owner.mName.get(),shift,reinterpret_cast<uintptr_t>(&owner));
    // Resolve the original, unwrapped content before native cached formatting.
    // Keep only value strings; never retain a stack, control or renderer pointer.
    auto const& packs=TaczMod::getInstance().gunPacks();
    auto const packGeneration=packs.generation();
    std::shared_ptr<CachedAttachmentTooltip> attachment;
    {
        std::lock_guard lock(cacheMutex);
        if (tooltipWorld==generation && tooltipPackGeneration==packGeneration) {
            if (auto it=attachmentTooltips.find(mContent.get());it!=attachmentTooltips.end()) {
                attachment=it->second;
                attachment->lastUsed=++attachmentTooltipUse;
            }
        }
    }
    if (!attachment) {
        if (auto decodedId=pack::decodeTooltipIdentityMarker(mContent.get()); decodedId && packs.attachment(*decodedId)) {
            {
                std::lock_guard lock(cacheMutex);
                if (tooltipWorld==generation && tooltipPackGeneration==packGeneration) {
                    if (auto it=attachmentTooltipsById.find(*decodedId);it!=attachmentTooltipsById.end()) {
                        attachment=it->second;
                        attachment->lastUsed=++attachmentTooltipUse;
                    }
                }
            }
            if (!attachment) {
                auto const locale=getI18n().getCurrentLanguage()->getFullLanguageCode();
                auto rebuilt=pack::buildAttachmentTooltip(packs,*decodedId,locale,{},{},{},false);
                rebuilt.upperLines.front()+=pack::tooltipIdentityMarker(decodedId->toString());
                pack::ItemTooltip const collapsed{rebuilt.textLines(false),std::nullopt};
                pack::ItemTooltip const expanded{rebuilt.textLines(true),std::nullopt};
                pack::AttachmentTooltipVariants variants{collapsed.text(),expanded.text()};
                std::lock_guard lock(cacheMutex);
                if (enabled && generation==shooter::worldToken() && packGeneration==packs.generation()) {
                    attachment=storeAttachmentTooltipLocked(generation,packGeneration,decodedId,std::move(variants),std::move(rebuilt));
                }
            }
        }
    }
    tooltipTrace(attachment ? "matched" : "native",
        owner.mName.get()+":contentBytes="+std::to_string(mContent->size())+":formattedBytes="+std::to_string(mFormattedContent->size()),
        shift,reinterpret_cast<uintptr_t>(&owner));
    auto renderNative=[&](std::optional<TooltipStyleTicket> const& style) {
        if (!style) { origin(context,client,owner,pass); return; }
        TooltipStyleFontSample fontSample;
        {
            TooltipStyleFontScope capture(&fontSample);
            origin(context,client,owner,pass);
        }
        logNativeTooltipStyle(*style,*this,owner,client,pass,fontSample);
    };
    if (attachment) {
        float alpha=owner.mAlpha;
        if (!std::isfinite(alpha) || alpha<=0) return;
        auto const& value=attachment->variants.select(shift);
        auto const& rich=attachment->attachment;
        if (nativeAttachmentTooltip && !(shift && rich.supportBanner)) {
            // Render cannot reliably rebuild layout after changing mContent.
            // Only paint a native box the engine has prepared for this text.
            bool changed=mContent.get()!=value;
            auto const box=mBoxDimensions.get();
            bool ready=!mFormattedContent->empty() && std::isfinite(box.x) && std::isfinite(box.y) && box.x>0 && box.y>0;
            tooltipTrace("native-box",owner.mName.get()+":changed="+std::to_string(changed)+":ready="+std::to_string(ready)
                +":formattedBytes="+std::to_string(mFormattedContent->size())+":box="+std::to_string(box.x)+"x"+std::to_string(box.y),
                shift,reinterpret_cast<uintptr_t>(&owner));
            if (!changed && ready) {
                tooltipImage.reset();
                renderNative(tooltipStyleTicket(TooltipStyleKind::NativeAttachment,shift));
                return;
            }
            if (changed && nativeAttachmentTooltip.exchange(false))
                logger().warn("[item-tooltip] native layout does not match the selected attachment text; falling back to self-drawn attachment tooltip");
        }
        auto repo=client.getMinecraftGame_DEPRECATED().getFontRepository();
        auto font=bitmapFont(*repo);
        if (font) {
            auto const& viewport=client.getGuiData()->mScreenSizeData->clientUIScreenSize.get();
            auto const cursor=mCursorPosition.get();
            if (shift && rich.supportBanner) {
                std::vector<pack::SupportedGunIcon> cachedGuns;
                bool useCachedGuns=false;
                if (rich.supportedGuns.empty()) {
                    auto targetId=attachment->id;
                    if (targetId.ns.empty() || targetId.path.empty()) {
                        if (auto decoded=pack::decodeTooltipIdentityMarker(mContent.get())) targetId=*decoded;
                    }
                    if (!targetId.ns.empty() && !targetId.path.empty()) {
                        bool cacheHit=false;
                        {
                            std::lock_guard lock(cacheMutex);
                            if (tooltipWorld==generation && tooltipPackGeneration==packGeneration) {
                                if (auto it=supportedGunIconsCache.find(targetId);it!=supportedGunIconsCache.end()) {
                                    cachedGuns=it->second;
                                    cacheHit=true;
                                }
                            }
                        }
                        if (!cacheHit) {
                            cachedGuns=pack::buildSupportedGunIcons(packs,targetId);
                            std::lock_guard lock(cacheMutex);
                            if (enabled && generation==shooter::worldToken() && packGeneration==packs.generation()) {
                                if (tooltipWorld!=generation || tooltipPackGeneration!=packGeneration) {
                                    clearTooltipCaches();
                                    tooltipWorld=generation;
                                    tooltipPackGeneration=packGeneration;
                                }
                                supportedGunIconsCache.insert_or_assign(targetId,cachedGuns);
                            }
                        }
                        useCachedGuns=true;
                    }
                }
                if (useCachedGuns) {
                    pack::AttachmentRichTooltip richWithGuns=rich;
                    richWithGuns.supportedGuns=std::move(cachedGuns);
                    if (drawAttachmentTooltip(context,*font,richWithGuns,cursor.x,cursor.y,viewport.x,viewport.y,alpha,owner.mName.get(),shift,
                            TooltipSurface::Inventory,layer)) return;
                } else {
                    if (drawAttachmentTooltip(context,*font,rich,cursor.x,cursor.y,viewport.x,viewport.y,alpha,owner.mName.get(),shift,
                            TooltipSurface::Inventory,layer)) return;
                }
            } else {
                auto lines=pack::tooltipLines(value);
                if (drawTooltip(context,*font,lines,cursor.x,cursor.y,viewport.x,viewport.y,alpha,owner.mName.get(),shift,
                        TooltipSurface::Inventory,layer)) return;
            }
        }
    }
    tooltipImage.reset();
    struct Scope { Scope(){tooltipRendering=true;} ~Scope(){tooltipRendering=false;} } scope;
    std::optional<TooltipStyleTicket> style;
    if (tooltipStyleActive() && !mContent->empty())
        style=tooltipStyleTicket(attachment ? TooltipStyleKind::NativeAttachment : TooltipStyleKind::Other,shift,mContent.get());
    renderNative(style);
    if (!tooltipImage) return;
    auto icon=std::move(*tooltipImage); tooltipImage.reset();
    context.flushText(0,std::nullopt);
    std::lock_guard lock(cacheMutex);
    if (bindImages(context) && image(context,icon.path,{icon.x,icon.y},{16,16})) {
        if (iconDiagnostics.insert("tooltip:"+client.getScreenName()).second)
            logger().info("[item-icons] tooltip painted screen={} path={}",client.getScreenName(),icon.path);
    }
}
bool slotHook=false,slotUpdateHook=false,batchHook=false,tooltipFontHook=false,tooltipPaintHook=false,passesHook=false,flyingHook=false,cloneHook=false;
void draw(MinecraftUIRenderContext& context) {
    auto generation=shooter::worldToken(); if (!generation) return;
    IClientInstance& client=context.mClient;
    if (!shooter::ownsClient(&client)) return;
    auto player=client.getLocalPlayer(); if (!player || !player->isAlive() || player->isSpectator()) return;
    if (!client.getScreenName().starts_with("hud_screen")) return;
    std::lock_guard lock(cacheMutex);
    if (!bindImages(context)) return;
    auto now=nowMs();
    std::vector<Hit> hits;
    { std::lock_guard queueLock(queueMutex); hits.swap(pending); }
    for (auto const& hit:hits) if (hit.world==world && now-hit.at<=500) {
        marker.mark(hit.at,hit.kill,hit.head);
    }
    if (client.getOptions().getHideHud()) return;
    auto gun=nbt::readGun(player->getSelectedItem()); if (!gun) return;
    auto const& packs=TaczMod::getInstance().gunPacks();
    auto entry=packs.gun(gun->gunId);
    auto display=entry && entry->index.display ? packs.gunDisplay(*entry->index.display) : nullptr;
    if (!entry || !display) return;
    auto const& data=entry->data;
    auto const& screen=client.getGuiData()->mScreenSizeData->clientUIScreenSize.get();
    float width=screen.x,height=screen.y;
    if (!std::isfinite(width) || !std::isfinite(height) || width<130 || height<60) return;
    auto repo=client.getMinecraftGame_DEPRECATED().getFontRepository();
    auto bitmap=bitmapFont(*repo);
    if (!bitmap) return; // repository not yet ready; no dangling/cached font reference
    auto& font=*bitmap;
    float fontUnit=model::hud::bitmapScale(static_cast<float>(context.getLineLength(font,"0",1,false)));
    bool dummy=gun->dummyAmmo.has_value();
    auto ammoKey=gun->gunId.toString()+":"+std::to_string(player->getSelectedItemSlot())+":"
        +std::to_string(gun->dummyAmmo.value_or(-1))+":"+std::to_string(player->isCreative());
    if (ammoGun!=ammoKey || countAt<0 || now-countAt>=50) {
        ammoGun=ammoKey; countAt=now;
        reserve=gun::reserveAmmoCount(!player->isCreative(),gun->dummyAmmo,
            !dummy && data.ammoId ? nbt::countAmmo(*player,*data.ammoId) : 0);
    }
    bool inventory=data.reload.type==pack::FeedType::Inventory;
    auto heat=shooter::syncedHeat(gun->gunId,player->getSelectedItemSlot(),gun->heat.value_or(gun::HeatState{}));
    bool overheated=data.heat && heat.locked;
    int amount=model::hud::currentAmmo(inventory ? reserve : gun->ammo,gun->barrel,data.bolt);
    auto capacity=nbt::maxAmmoCount(*gun,data);
    auto current=model::hud::ammoText(amount,capacity,display->ammoPercent);
    auto spare=model::hud::reserveText(reserve,player->isCreative(),data.reload.infinite,inventory);
    float currentWidth=static_cast<float>(context.getLineLength(font,current,fontUnit,false));
    auto hud=model::hud::layout(width,height,currentWidth);
    context.fillRectangle(RectangleArea{hud.line.x,hud.line.z,hud.line.y,hud.line.w},White,1);
    context.flushImages(White,1,HashedString{"ui_fillColor"});
    text(context,font,current,hud.current,fontUnit*model::hud::Layout::CurrentScale,rgb(model::hud::currentColor(amount,capacity,inventory,dummy,overheated)));
    text(context,font,spare,hud.reserve,fontUnit*model::hud::Layout::ReserveScale,rgb(model::hud::reserveColor(inventory,dummy)));
    auto gameVersion=std::to_string(SharedConstants::MajorVersion())+"."+std::to_string(SharedConstants::MinorVersion())
        +"."+std::to_string(SharedConstants::PatchVersion());
    auto version=model::hud::versionText(gameVersion,TACZ_VERSION);
    text(context,font,version,hud.version,fontUnit*model::hud::Layout::VersionScale,Gray,true);
    context.flushText(0,std::nullopt);
    auto icon=(amount<=0 || overheated) && display->hudEmpty ? display->hudEmpty : display->hud;
    if (icon) image(context,pack::assetPath(*icon,"textures",".png"),hud.gunIcon,model::hud::Layout::GunSize,(amount<=0 || overheated) && !display->hudEmpty ? mce::Color{1.f,.3f,.3f,1.f} : White);
    auto mode=gun->fireMode==pack::FireMode::Auto ? "auto" : gun->fireMode==pack::FireMode::Burst ? "burst" : "semi";
    image(context,std::string("assets/tacz/textures/hud/fire_mode_")+mode+".png",hud.fireMode,model::hud::Layout::ModeSize);
    if (data.heat) {
        float progress=gun::heatProgress(*data.heat,heat.amount);
        float scale=heatScale=model::heatHud::scale(heatScale,progress);
        auto tint=rgb(model::heatHud::color(progress,overheated,static_cast<int>((now/50)%20)));
        auto label=model::heatHud::label(progress,overheated);
        float x=width/2,y=height/2;
        context.fillRectangle(RectangleArea{x-30*scale,x-30*scale+static_cast<int>(progress*60)*scale,y+30*scale,y+34*scale},tint,.62f);
        context.flushImages(White,1,HashedString{"ui_fillColor"});
        image(context,"assets/tacz/textures/hud/heat_base.png",{x-64*scale,y-44*scale},{128*scale,128*scale},overheated ? tint : White);
        float labelScale=fontUnit*scale;
        float labelWidth=static_cast<float>(context.getLineLength(font,label,labelScale,false));
        text(context,font,label,{x-labelWidth/2,y+38*scale},labelScale,overheated ? tint : White,true);
        context.flushText(0,std::nullopt);
    }
    auto hudRevision=debug::hudRevision.load();
    if (loggedHudRevision!=hudRevision) {
        loggedHudRevision=hudRevision;
        auto sources=font.getFontSources();
        logger().info("[hud-layout] world={} gun={} magazine={} rawChamber={} bolt={} effective={} text={} reserve={} percent={} GUI={}x{} guiScale={} bitmap={} digitAdvance={} fontUnit={} wrapHeight={} nativeScale={} version={}",
            world,gun->gunId.toString(),gun->ammo,gun->barrel,data.bolt ? static_cast<int>(*data.bolt) : -1,amount,current,spare,display->ammoPercent,
            width,height,client.getGuiData()->mGuiScale,static_cast<std::string const&>(sources.first),
            context.getLineLength(font,"0",1,false),fontUnit,font.getWrapHeight(),font.getScaleFactor(),version);
    }
    auto animation=anim::hudState(); auto aiming=aim::snapshot();
    bool same=animation.world==world && animation.gun==gun->gunId && animation.client==clientOwner;
    model::hud::CrosshairState cross;
    cross.holding=true; cross.firstPerson=client.getOptions().getPlayerViewPerspective()==0;
    cross.reloading=gun::isReloading(shooter::reloadState()); cross.animationHide=same && animation.hideCrosshair;
    cross.puttingAway=animation.puttingAway; cross.forceInAds=display->showCrosshair;
    cross.aim=aiming.world==world && aiming.gun==gun->gunId ? aiming.progress : 0;
    if (model::hud::crosshairVisible(cross)) image(context,"assets/tacz/textures/crosshair/normal/"+crosshair+".png",{width/2-8,height/2-8},{16,16},White,.9f);
    auto hit=marker.sample(now);
    if (hit.alpha>0) {
        auto color=hit.red ? mce::Color{1.f,0.f,0.f,1.f} : White;
        for (int q=0;q<4;++q) {
            float u=q%2 ? .5f : 0,v=q/2 ? .5f : 0;
            float x=width/2-8+(q%2 ? 8+hit.offset : -hit.offset);
            float y=height/2-8+(q/2 ? 8+hit.offset : -hit.offset);
            image(context,"assets/tacz/textures/crosshair/hit/hit_marker.png",{x,y},{8,8},color,hit.alpha,{u,v},{.5f,.5f});
        }
    }
}
bool drawTooltipContent(MinecraftUIRenderContext& context,Font& bitmapFont,std::span<std::string const> lines,
    float cursorX,float cursorY,float viewportW,float viewportH,float alpha,std::string_view id,bool shift,
    TooltipSurface surface,NinePatchLayer const* layer,pack::AttachmentRichTooltip const* expanded) {
    if (lines.empty() || !std::isfinite(alpha) || alpha<=0) return false;

    auto widthOf=[&](std::string const& line) { return float(context.getLineLength(bitmapFont,line,1,false)); };
    float width=1.f;
    for (auto const& line:lines) width=std::max(width,widthOf(line));
    float const lineHeight=bitmapFont.getWrapHeight();
    if (!std::isfinite(lineHeight) || lineHeight<=0) return false;
    tip::AttachmentGridLayout grid{};
    tip::BoxLayout box;
    if (expanded) {
        for (auto const& line:expanded->lowerLines) width=std::max(width,widthOf(line));
        width=std::max(width,widthOf(*expanded->supportBanner)+2.f*tip::SupportInset);
        grid=tip::computeAttachmentGridLayout(width,lineHeight,lines.size(),expanded->lowerLines.size(),expanded->supportedGuns.size());
        box=tip::computeTooltipLayout(cursorX,cursorY,grid.contentWidth,grid.contentHeight,viewportW,viewportH);
        box.lineStep=lineHeight*box.scale;
    } else {
        box=tip::computeTooltipLayout(cursorX,cursorY,width,lineHeight,lines.size(),viewportW,viewportH);
    }
    if (box.scale<=0) return false;

    auto const style=activeTooltipBackground(context);
    auto slice=style.slice;
    if (expanded) {
        slice.w*=box.scale; slice.e*=box.scale; slice.n*=box.scale; slice.s*=box.scale;
    }
    auto const quads=tip::buildNineSliceQuads(box.boxX,box.boxY,box.boxW,box.boxH,slice);
    bool textured=false;
    if (quads.count) {
        auto const* native=matchingTooltipTexture(layer,style);
        textured=native && drawTooltipTexture(context,quads,*native,alpha);
        if (!textured) {
            auto const texture=context.getTexture(ResourceLocation(Core::PathView(style.resourcePath),style.fs),false);
            textured=drawTooltipTexture(context,quads,texture,alpha);
        }
    }
    if (!textured) drawTooltipRectangle(context,box,alpha);
    if (expanded) drawSupportedGuns(context,*expanded,grid,box,alpha);

    TextMeasureData const measure{box.scale,0,false,false,false,ui::TextAlignment::Left};
    CaretMeasureData const caret{-1,false};
    float const textRight=box.textX+box.textW+(expanded ? box.scale : 1.f);
    auto drawLine=[&](std::string const& line,float x,float y,mce::Color const& color) {
        context.drawText(bitmapFont,RectangleArea{x,textRight,y,y+box.lineStep},std::string(line),
            color,alpha,ui::TextAlignment::Left,measure,caret);
    };
    auto drawLines=[&](std::span<std::string const> section,float y) {
        for (auto const& line:section) {
            drawLine(line,box.textX,y,White);
            y+=box.lineStep;
        }
    };
    drawLines(lines,box.textY);
    if (expanded) {
        drawLine(*expanded->supportBanner,box.textX+tip::SupportInset*box.scale,
            box.textY+(grid.bannerY+tip::SupportInset)*box.scale,rgb(0xE3F2FD));
        drawLines(expanded->lowerLines,box.textY+grid.lowerTextY*box.scale);
    }
    context.flushText(0,std::nullopt);

    if (!id.empty()) {
        auto const kind=surface==TooltipSurface::Inventory ? TooltipStyleKind::Inventory : TooltipStyleKind::Refit;
        if (auto ticket=tooltipStyleTicket(kind,shift)) {
            auto const source=!textured ? "fallback-rect" : style.fromNativeLayer ? "native-layer" : "default-pack";
            auto const lineCount=lines.size()+(expanded ? 1+expanded->lowerLines.size() : 0);
            logSelfDrawnTooltipStyle(*ticket,context.mClient,id,{cursorX,cursorY},{viewportW,viewportH},box,
                lineHeight,alpha,lineCount,source,style.resourcePath);
        }
    }
    return true;
}
} // namespace

bool drawTooltip(MinecraftUIRenderContext& context,Font& bitmapFont,std::span<std::string const> lines,
    float cursorX,float cursorY,float viewportW,float viewportH,float alpha,std::string_view id,bool shift,
    TooltipSurface surface,NinePatchLayer const* layer) {
    return drawTooltipContent(context,bitmapFont,lines,cursorX,cursorY,viewportW,viewportH,alpha,id,shift,surface,layer,nullptr);
}

bool drawAttachmentTooltip(MinecraftUIRenderContext& context,Font& bitmapFont,pack::AttachmentRichTooltip const& attachment,
    float cursorX,float cursorY,float viewportW,float viewportH,float alpha,std::string_view id,bool shift,
    TooltipSurface surface,NinePatchLayer const* layer) {
    if (shift && attachment.supportBanner)
        return drawTooltipContent(context,bitmapFont,attachment.upperLines,cursorX,cursorY,viewportW,viewportH,alpha,id,shift,surface,layer,&attachment);
    auto const lines=attachment.textLines(false);
    return drawTooltip(context,bitmapFont,lines,cursorX,cursorY,viewportW,viewportH,alpha,id,shift,surface,layer);
}

void load() {}

bool drawUiImage(MinecraftUIRenderContext& context,std::string const& path,glm::vec2 pos,glm::vec2 size,
    mce::Color color,float alpha,glm::vec2 uv,glm::vec2 span) {
    std::lock_guard lock(cacheMutex);
    try { return bindImages(context) && image(context,path,pos,size,color,alpha,uv,span); }
    catch (std::exception const& e) { if (!warned.exchange(true)) logger().warn("[hud] ui image failed: {}",e.what()); return false; }
}
void enable() {
    configure();
    enabled=true;
    slotHook=PackSlotIcon::hook()==0;
    slotUpdateHook=PackSlotUpdate::hook()==0;
    batchHook=PackSlotBatch::hook()==0;
    passesHook=PackSlotPasses::hook()==0;
    flyingHook=PackFlyingIcon::hook()==0;
    cloneHook=PackSlotClone::hook()==0;
    tooltipFontHook=PackTooltipFont::hook()==0;
    tooltipPaintHook=PackTooltipPaint::hook()==0;
    try { tooltipUpdateHookCode=PackTooltipUpdate::hook(); }
    catch (...) { tooltipUpdateHookCode=-1; }
    tooltipUpdateHook=tooltipUpdateHookCode==0;
    auto installGuiHook=[](auto hook) {
        try { return hook(true)==0; }
        catch (...) { return false; }
    };
    guiItemHook=installGuiHook(&PackGuiItem::hook);
    guiItemChunkHook=installGuiHook(&PackGuiItemChunk::hook);
    guiBatchBeginHook=installGuiHook(&PackGuiBatchBegin::hook);
    guiBatchEndHook=installGuiHook(&PackGuiBatchEnd::hook);
    guiIconBatchReady=guiItemChunkHook && guiBatchBeginHook && guiBatchEndHook;
    logger().info("[gui-icon] renderGuiItemNew={} renderGuiItemInChunk={} beginSharedMeshBatch={} endSharedMeshBatch={}",
        guiItemHook,guiItemChunkHook,guiBatchBeginHook,guiBatchEndHook);
    logger().info("[tooltip] hooks update={} calls={} code={} observeOnly=true",tooltipUpdateHook.load(),tooltipUpdateCalls.load(),tooltipUpdateHookCode);
    logger().info("[item-icons] update={} render={} batchRoute={} tooltipFont={} tooltipPaint={} (actual screen draws logged separately)",slotUpdateHook,slotHook,batchHook,tooltipFontHook,tooltipPaintHook);
    logger().info("[item-icons] flatPasses={} flying={} clone={} cursor=controller-group-match",passesHook,flyingHook,cloneHook);
    listener=ll::event::EventBus::getInstance().emplaceListener<ll::event::AfterUIRenderEvent>([](ll::event::AfterUIRenderEvent& event) {
        if (tooltipDiagUntil.load(std::memory_order_relaxed)) tooltipTrace("frame","UI",shooter::tooltipShiftHeld());
        if (!shooter::worldToken()) return;
        auto const& tree=event.screenView().mVisualTree;
        if (!tree || !std::string_view(*tree->mRootControlName).ends_with(".hud_screen")) return;
        try { draw(event.uiRenderContext()); }
        catch (std::exception const& e) { if (!warned.exchange(true)) logger().warn("[hud] draw failed: {}",e.what()); }
    });
}
void onPackReload() {
    {
        std::lock_guard lock(tooltipDiagMutex);
        tooltipStyleItems.clear();
    }
    std::lock_guard lock(cacheMutex);
    guiIconBatches.clear();
    releaseTextures();
    boundPackGeneration=0;
    tooltipPackGeneration=0;
    countAt=-1; ammoGun.clear();
    clearTooltipCaches(); tooltipWorld=0; tooltipImage.reset();
    slotIdentities.clear();
}
void releaseWorld(IClientInstance const* client) {
    std::lock_guard lock(cacheMutex);
    if (tooltipBackground && tooltipBackground->key.client==reinterpret_cast<uintptr_t>(client)) tooltipBackground.reset();
    if (clientOwner && clientOwner!=reinterpret_cast<uintptr_t>(client)) return;
    guiIconBatches.clear();
    releaseTextures(); world=0; clientOwner=0; boundPackGeneration=0; tooltipPackGeneration=0; countAt=-1; ammoGun.clear(); marker={};
    heatScale=.25f;
    clearTooltipCaches(); tooltipWorld=0; tooltipImage.reset();
    slotIdentities.clear();
    cursorDiagnostics.clear();
    iconDrawCounts.clear();
    std::lock_guard queueLock(queueMutex); pending.clear();
}
void rememberTooltip(std::string text,std::string icon) {
    auto generation=shooter::worldToken(); if (!enabled || !generation) return;
    auto packGeneration=TaczMod::getInstance().gunPacks().generation();
    std::lock_guard lock(cacheMutex);
    if (tooltipWorld!=generation || tooltipPackGeneration!=packGeneration) clearTooltipCaches();
    tooltipWorld=generation; tooltipPackGeneration=packGeneration;
    if (tooltipIcons.size()>=16) tooltipIcons.clear();
    tooltipIcons[std::move(text)]=std::move(icon);
}
void rememberAttachmentTooltip(pack::AttachmentTooltipVariants variants) {
    rememberAttachmentTooltip(std::move(variants),{});
}
void rememberAttachmentTooltip(pack::AttachmentTooltipVariants variants,pack::AttachmentRichTooltip attachment) {
    auto generation=shooter::worldToken(); if (!enabled || !generation) return;
    auto packGeneration=TaczMod::getInstance().gunPacks().generation();
    std::lock_guard lock(cacheMutex);
    if (tooltipWorld!=generation || tooltipPackGeneration!=packGeneration) clearTooltipCaches();
    tooltipWorld=generation; tooltipPackGeneration=packGeneration;
    auto collapsed=attachmentTooltips.find(variants.collapsed);
    auto expanded=attachmentTooltips.find(variants.expanded);
    if (collapsed!=attachmentTooltips.end() && expanded!=attachmentTooltips.end() && collapsed->second==expanded->second) {
        auto& cached=*collapsed->second;
        if (cached.variants.collapsed==variants.collapsed && cached.variants.expanded==variants.expanded) {
            cached.lastUsed=++attachmentTooltipUse;
            return;
        }
    }
    auto id=pack::decodeTooltipIdentityMarker(variants.collapsed);
    if (!id) id=pack::decodeTooltipIdentityMarker(variants.expanded);
    storeAttachmentTooltipLocked(generation,packGeneration,id,std::move(variants),std::move(attachment));
}
void traceTooltipGeneration(std::string const& id,bool shift) { tooltipTrace("generate",id,shift); }
void rememberTooltipStyleItem(std::string const& text,pack::ItemKind kind) {
    if (!tooltipStyleActive() || text.empty() || text.size()>TooltipStyleMaxTextBytes) return;
    auto const generation=shooter::worldToken();
    std::lock_guard lock(tooltipDiagMutex);
    if (!generation || !tooltipStyleActive()) return;
    if (tooltipStyleWorld!=generation) {
        tooltipStyleWorld=generation;
        tooltipStyleItems.clear();
    }
    if (tooltipStyleItems.size()>=32 && !tooltipStyleItems.contains(text)) tooltipStyleItems.erase(tooltipStyleItems.begin());
    tooltipStyleItems.insert_or_assign(text,kind);
}
void disable() {
    enabled=false;
    guiIconBatchReady=false;
    if (guiItemHook) PackGuiItem::unhook(); guiItemHook=false;
    if (guiItemChunkHook) PackGuiItemChunk::unhook(); guiItemChunkHook=false;
    if (guiBatchBeginHook) PackGuiBatchBegin::unhook(); guiBatchBeginHook=false;
    if (guiBatchEndHook) PackGuiBatchEnd::unhook(); guiBatchEndHook=false;
    {
        std::lock_guard lock(tooltipDiagMutex);
        tooltipDiagUntil=0;
        tooltipStyleRemaining=0;
        tooltipStyleItems.clear();
    }
    if (slotHook) PackSlotIcon::unhook(); slotHook=false;
    if (slotUpdateHook) PackSlotUpdate::unhook(); slotUpdateHook=false;
    if (batchHook) PackSlotBatch::unhook(); batchHook=false;
    if (passesHook) PackSlotPasses::unhook(); passesHook=false;
    if (flyingHook) PackFlyingIcon::unhook(); flyingHook=false;
    if (cloneHook) PackSlotClone::unhook(); cloneHook=false;
    if (tooltipFontHook) PackTooltipFont::unhook(); tooltipFontHook=false;
    if (tooltipPaintHook) PackTooltipPaint::unhook(); tooltipPaintHook=false;
    if (tooltipUpdateHook.exchange(false)) {
        bool removed=PackTooltipUpdate::unhook();
        logger().info("[tooltip] unhook update={} calls={}",removed,tooltipUpdateCalls.load());
    }
    if (listener) ll::event::EventBus::getInstance().removeListener(listener);
    listener=nullptr;
    std::lock_guard lock(cacheMutex);
    tooltipBackground.reset();
    guiIconBatches.clear();
    releaseTextures(); world=0; clientOwner=0; countAt=-1; marker={};
    clearTooltipCaches(); tooltipWorld=0; tooltipImage.reset();
    slotIdentities.clear();
    cursorDiagnostics.clear();
    iconDrawCounts.clear();
    std::lock_guard queueLock(queueMutex); pending.clear();
}
} // namespace tacz::client::hud
