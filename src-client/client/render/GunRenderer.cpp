#include "client/render/GunRenderer.h"
#include "client/render/WorkbenchRenderer.h"
#include "gun/WorkbenchCraft.h"

#include <algorithm>
#include <exception>
#include <chrono>
#include <cmath>
#include <limits>
#include <list>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <string>
#include <variant>
#include <type_traits>
#include <utility>

#include <glm/glm.hpp>
#include <stb_image.h>

#include "ll/api/io/Logger.h"
#include "ll/api/memory/Hook.h"

#include "mc/client/game/IClientInstance.h"
#include "mc/client/options/IOptionRegistry.h"
#include "mc/common/Globals.h"
#include "mc/deps/minecraft_renderer/framebuilder/FrameBuilder.h"
#include "mc/deps/minecraft_renderer/framebuilder/dragon/RenderMetadata.h"
#include "mc/deps/minecraft_renderer/renderer/BedrockTextureData.h"
#include "mc/client/gui/screens/ScreenContext.h"
#include "mc/client/player/LocalPlayer.h"
#include "mc/client/renderer/BaseActorRenderContext.h"
#include "mc/client/renderer/RenderMaterialGroup.h"
#include "mc/client/renderer/SupplementaryFieldAutoGenerationMode.h"
#include "mc/client/renderer/Tessellator.h"
#include "mc/client/renderer/TextureGroup.h"
#include "mc/client/renderer/actor/ActorRenderData.h"
#include "mc/client/renderer/actor/DataDrivenRenderer.h"
#include "mc/client/renderer/actor/ItemRenderer.h"
#include "mc/client/renderer/game/ItemInHandRenderer.h"
#include "mc/client/renderer/game/LevelRendererPlayer.h"
#include "mc/deps/core/container/Blob.h"
#include "mc/deps/core/file/PathView.h"
#include "mc/deps/core/image/Image.h"
#include "mc/deps/core/image/ImageFormat.h"
#include "mc/deps/core/image/ImageUsage.h"
#include "mc/deps/core/math/AlphaUsage.h"
#include "mc/deps/core/math/Matrix.h"
#include "mc/deps/core/resource/ResourceFileSystem.h"
#include "mc/deps/core/resource/ResourceLocation.h"
#include "mc/deps/core/renderer/RenderMaterialInfo.h"
#include "mc/deps/core/string/HashedString.h"
#include "mc/deps/ecs/gamerefs_entity/EntityContext.h"
#include "mc/entity/components/ActorRotationComponent.h"
#include "mc/entity/components/SwimAmountComponent.h"
#include "mc/util/MolangScriptArg.h"
#include "mc/util/MolangVariableMap.h"
#include "mc/deps/core_graphics/ImageBuffer.h"
#include "mc/deps/core_graphics/TextureSetLayerType.h"
#include "mc/deps/core_graphics/enums/PrimitiveMode.h"
#include "mc/deps/minecraft_renderer/game/ItemContextFlags.h"
#include "mc/deps/minecraft_renderer/renderer/BedrockTexture.h"
#include "mc/deps/minecraft_renderer/renderer/MaterialPtr.h"
#include "mc/deps/minecraft_renderer/renderer/RenderMaterial.h"
#include "mc/deps/minecraft_renderer/renderer/Mesh.h"
#include "mc/deps/minecraft_renderer/renderer/MeshData.h"
#include "mc/deps/minecraft_renderer/renderer/TexturePtr.h"
#include "mc/deps/minecraft_renderer/renderer/TextureContainer.h"
#include "mc/deps/minecraft_renderer/resources/ClientTexture.h"
#include "mc/deps/minecraft_renderer/resources/OffscreenCaptureDescription.h"
#include "mc/deps/minecraft_renderer/resources/ServerTexture.h"
#include "mc/deps/nbt/CompoundTag.h"
#include "mc/deps/nbt/CompoundTagVariant.h"
#include "mc/deps/renderer/Camera.h"
#include "mc/deps/renderer/MatrixStack.h"
#include "mc/world/actor/item/ItemActor.h"
#include "mc/world/actor/player/Inventory.h"
#include "mc/world/item/ItemStack.h"

#include "mc/client/renderer/ActorShaderManager.h"
#include "mc/client/renderer/blockactor/BlockActorRenderDispatcher.h"
#include "mc/client/renderer/blockactor/MovingBlockActorRenderer.h"
#include "mc/client/renderer/ptexture/LightTexture.h"
#include "mc/deps/core/math/Vec2.h"
#include "mc/deps/core/math/Vec4.h"
#include "mc/world/level/BlockSource.h"
#include "mc/world/level/block/Block.h"
#include "mc/world/level/block/BlockRenderLayer.h"
#include "mc/world/level/block/BrightnessPair.h"
#include "mc/world/level/block/VanillaStates.h"
#include "mc/world/level/block/actor/BlockActorRendererId.h"
#include "mc/world/level/block/actor/ItemFrameBlockActor.h"

#include <fmt/format.h>
#include <glm/gtc/matrix_transform.hpp>

#include "debug/RenderDebug.h"
#include "client/animation/GunAnimation.h"
#include "client/animation/ViewTurnInertia.h"
#include "client/render/HandTurnCapture.h"
#include "client/gameplay/ClientShooter.h"
#include "client/gameplay/ClientAim.h"
#include "client/render/PlayerArms.h"
#include "client/render/RuntimeParticles.h"
#include "client/render/SkinTextureSource.h"
#include "client/render/ThirdPersonPose.h"
#include "client/ui/RefitScreen.h"
#include "gun/HitInput.h"
#include "gun/ItemFrameRules.h"
#include "gun/SlotAdapters.h"
#include "model/AmmoVisual.h"
#include "model/AttachmentRenderState.h"
#include "model/BulletHole.h"
#include "model/GeoModel.h"
#include "model/GunModelRules.h"
#include "model/ItemCardMesh.h"
#include "model/ItemFrameTransform.h"
#include "model/LabPbrConverter.h"
#include "model/LaserBeam.h"
#include "model/PackItemTransforms.h"
#include "model/AttachmentPlacement.h"
#include "model/ScopeWindow.h"
#include "model/ScopePerformance.h"
#include "pack/AttachmentAssets.h"
#include "pack/AttachmentEffects.h"
#include "model/HeldLighting.h"
#include "model/RenderResourceKey.h"
#include "model/Aiming.h"
#include "model/RefitPlacement.h"
#include "model/RefitView.h"
#include "model/FunctionalBones.h"
#include "model/MeshDiagnostics.h"
#include "model/RigidGunModel.h"
#include "model/PackedUV.h"
#include "model/LocalMeshFrame.h"
#include <glm/gtc/packing.hpp>
#include <cstring>
#include "model/GunAlpha.h"
#include "model/ThirdPersonTransform.h"
#include "client/render/CameraBones.h"
#include "mod/TaczMod.h"
#include "nbt/GunItem.h"
#include "nbt/PackItem.h"
#include "pack/GunPackParser.h"
#include "pack/ShellAssets.h"
#include "pack/MuzzleAssets.h"
#include "model/MuzzleMaterialDiagnostics.h"

namespace tacz::client::render {
namespace {

using TextureVariant = std::variant<std::monostate, mce::TexturePtr, mce::ClientTexture, mce::ServerTexture>;

using FirstPersonSignature = void (ItemInHandRenderer::*)(BaseActorRenderContext&, Matrix const&, ItemContextFlags);
static_assert(std::is_same_v<decltype(&ItemInHandRenderer::renderFirstPerson), FirstPersonSignature>);
using RenderItemSignature = void (ItemInHandRenderer::*)(
    BaseActorRenderContext&, Actor&, ItemStack const&, bool, ItemContextFlags, bool, bool);
static_assert(std::is_same_v<decltype(&ItemInHandRenderer::renderItem), RenderItemSignature>);
using ItemRendererRenderSignature = void (ItemRenderer::*)(BaseActorRenderContext&, ActorRenderData&);
static_assert(std::is_same_v<decltype(&ItemRenderer::$render), ItemRendererRenderSignature>);
using DataDrivenRenderFn = void (DataDrivenRenderer::*)(BaseActorRenderContext&, ActorRenderData&);
static_assert(std::is_same_v<decltype(&DataDrivenRenderer::$render), DataDrivenRenderFn>);
using DamageOrGlidingXYFn = std::optional<std::pair<float, float>> (*)(Mob const&, float, bool);
static_assert(std::is_same_v<decltype(&ActorRenderData::getDamageOrGlidingXYRotation), DamageOrGlidingXYFn>);
using BlockActorRenderSignature = void (BlockActorRenderDispatcher::*)(
    BaseActorRenderContext&, BlockSource&, IVanillaRenderBlockActorComponent&, Block const&,
    Vec3 const&, BlockPos const&, bool, mce::MaterialPtr const&, mce::ClientTexture const*,
    int, std::optional<dragon::RenderMetadata>);
static_assert(std::is_same_v<decltype(static_cast<BlockActorRenderSignature>(&BlockActorRenderDispatcher::render)),
    BlockActorRenderSignature>);
static_assert(static_cast<uint8_t>(ItemContextFlags::FirstPersonPass) == (1 << 0));
static_assert(static_cast<uint8_t>(ItemContextFlags::WorldPass) == (1 << 1));
static_assert(static_cast<uint8_t>(ItemContextFlags::UIPass) == (1 << 2));
static_assert(static_cast<uint8_t>(ItemContextFlags::InHand) == (1 << 5));
using HeldLightSetup=void (ActorShaderManager::*)(ScreenContext&,BaseActorRenderContext&,Actor&,float) const;
static_assert(std::is_same_v<decltype(static_cast<HeldLightSetup>(&ActorShaderManager::setupShaderParameters)),HeldLightSetup>);
static_assert(std::is_same_v<decltype(&LevelRendererPlayer::bobView), void (LevelRendererPlayer::*)(Matrix&, float)>);
using MeshRenderSignature=void (mce::Mesh::*)(mce::MeshContext&,mce::MaterialPtr const&,TextureVariant const&,
    uint,uint,OffscreenCaptureDescription const&,mce::IndexBufferContainer const*) const;
static_assert(std::is_same_v<decltype(static_cast<MeshRenderSignature>(&mce::Mesh::renderMesh)),MeshRenderSignature>);
static_assert(std::is_same_v<decltype(&Tessellator::vertex),void (Tessellator::*)(float,float,float)>);
static_assert(std::is_same_v<decltype(&MatrixStack::push),MatrixStack::MatrixStackRef (MatrixStack::*)(bool)>);
using UploadContainer=BedrockTexture& (mce::TextureGroup::*)(ResourceLocation const&,mce::TextureContainer&&,std::string_view);
static_assert(std::is_same_v<decltype(static_cast<UploadContainer>(&mce::TextureGroup::uploadTexture)),UploadContainer>);
static_assert(std::is_constructible_v<mce::TextureContainer,cg::ImageBuffer&&,mce::AllowDroppingMips>);

ll::io::Logger& logger() { return TaczMod::getInstance().getSelf().getLogger(); }
int64_t shellWallMillis() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count();
}

// Everything needed to draw one gun display, built on first use on the render thread.
struct GunVisual {
    struct GroupMesh { std::optional<mce::Mesh> mesh; uint count=0; glm::vec3 origin{0}; };
    struct WindowMesh {
        GroupMesh outside, changing;
        std::vector<model::Vertex> outsideVertices, changingVertices;
        bool twoSided=false;
    };
    std::vector<std::unique_ptr<WindowMesh>> windowMeshes;
    struct WindowBatch {
        GroupMesh gpu,staticGpu;
        model::scope::Batch previous,staticBatch;
        std::vector<model::scope::Range> staticRanges;
        bool twoSided=false;
        bool staticReady=false;
        bool loggedRange=false;
    };
    std::unique_ptr<WindowBatch> windowBatch;
    std::vector<std::vector<model::Vertex>> windowSource;
    bool acog=false;
    bool                              failed = false; // logged once; retry after resource-scope refresh
    bool                              noModel = false;
    glm::mat4                         transform{1.0f};
    glm::mat4                         modelView{1.0f};
    glm::mat4                         idleView{1}, ironView{1};
    glm::mat4                         refitWhole{1};
    std::array<glm::mat4,model::refitview::SlotCount> refitViews;
    model::AimDynamics                modelFov{.5f, 1.2f, .5f};
    float                            idleModelFov=70,zoomModelFov=70;
    pack::AdsPreset                  ads=pack::legacyAdsPreset();
    bool                             lastAimGun=false;
    uint64_t                         aimResetSerial=0;
    std::optional<std::chrono::steady_clock::time_point> modelFovAt;
    bool frozen = false;
    int capturedDepthMode = 0;
    bool loggedAimProjection = false;
    std::vector<model::Vertex>        vertices; // baked rest pose, kept to rebuild the mesh
    model::GeoModel                   model;
    std::optional<std::array<float, 3>> thirdPersonScale;
    std::optional<std::array<float, 3>> groundScale;
    std::optional<std::array<float, 3>> fixedScale;
    pack::LayerGunShow                offhandShow;
    std::map<int, pack::LayerGunShow> hotbarShow;
    std::optional<std::array<float, 3>> mountOffset;
    model::RigidGunModel              rigid;
    model::BoneFrame                  frame;
    uint64_t                          frameRevision=0;
    glm::vec2                         frameTurn{0}, meshTurn{0};
    std::array<std::vector<std::unique_ptr<GroupMesh>>,2> rigidMeshes;
    std::array<bool,2>                 rigidReady{};
    bool                              warnedIncompatible=false;
    bool                              loggedInvalidMesh=false;
    uint64_t                          localHash=0;
    bool                              enableTransparency=false;
    bool                              warnedBlendFallback=false;
    std::vector<model::AlphaClass>     alphaClasses;
    std::vector<size_t>               opaqueGroups,alphaGroups;
    ArmPaths                          armPaths;
    uint64_t                          animationRevision = 0;
    size_t                            measuredFrames = 0;
    double                            measuredMs = 0;
    double                            maxMs = 0;
    std::optional<mce::Mesh>          mesh;
    bool                              meshTwoSided = false;
    uint                              vertexCount  = 0;
    struct Diagnostics {
        std::vector<model::Vertex> previous;
        glm::mat4 previousClip{1};
        bool hasClip=false;
        uint64_t hash=0, previousHash=0, rawHash=0;
        size_t frames=0, changes=0, topologyChanges=0, rawBytes=0;
        float maxDelta=0, maxClipDelta=0, uploadDelta=-1;
        int revision=-1;
        std::vector<glm::mat4> previousBones;
        std::chrono::steady_clock::time_point at=std::chrono::steady_clock::now();
    } diagnostics;
    std::unique_ptr<ResourceLocation> textureLocation;
    std::unique_ptr<ResourceLocation> cutoutLocation;
    std::unique_ptr<ResourceLocation> energyLocation;
    std::vector<std::unique_ptr<ResourceLocation>> pbrLocations;
    TextureVariant                    texture;
    TextureVariant                    cutoutTexture;
    TextureVariant                    energyTexture;
    std::weak_ptr<mce::TextureGroup>   textureOwner;
    std::unique_ptr<GunVisual>        shellAsset;
    bool shellAssetAttempted=false, shellBackendWarning=false;
    std::vector<int> shellWindows;
    std::optional<pack::ShellEjection> shellSettings;
    model::shell::Queue shells;
    model::shell::Queue thirdPersonShells;
    std::optional<pack::MuzzleFlash> muzzleSettings;
    int muzzleBone=-1;
    int laserBone = -1;
    std::vector<int> laserBones;
    std::optional<gun::laser::Config> laserConfig;
    model::muzzle::State muzzle;
    std::unique_ptr<GunVisual> muzzleAsset;
    bool muzzleAssetAttempted=false,muzzleMissingLogged=false,muzzleBackendWarning=false;
    std::array<bool,gun::RenderAttachmentSlots> attachmentLocatorWarnings{};
};

// Render diagnostics (/tacz rdebug). Materials:
//   0 entity_alphatest   1 renderer entity    2 renderer static
//   3 renderer alpha block   4 debug (vertex colour)   5 holo_hand_pointer
//   6/7 native held alphatest/blend in normal, moving-block in deferred/RTX
// Verified in game (0.2.2): 4 and 6 draw; 2 is not populated on ItemInHandRenderer.
constexpr int MaterialCount = 8;

char const* materialName(int index) {
    static constexpr char const* names[MaterialCount] = {
        "entity_alphatest",
        "renderer entity",
        "renderer static",
        "renderer alpha block",
        "debug",
        "holo_hand_pointer",
        "held alphatest (normal entity / PBR moving-block)",
        "held blend (normal entity / PBR moving-block)",
    };
    return index >= 0 && index < MaterialCount ? names[index] : "?";
}

std::mutex cacheMutex;
model::scope::PerformanceMode scopePerformance; // experimental merged ranges OFF by default

// Meshes, textures and materials are GPU resources. They are intentionally leaked at process
// exit: a static destructor could run after the renderer is gone. disable() empties them.
struct VisualKey {
    // Two guns may share the entire gun display yet use DIFFERENT ammo shells.
    pack::ResourceId gun,display,model,texture;
    auto operator<=>(VisualKey const&) const = default;
};
auto& cache     = *new std::map<VisualKey, GunVisual>;
auto& attachmentCache = *new std::map<pack::ResourceId,GunVisual>;
auto& adapterCache = *new std::map<pack::ResourceId,GunVisual>;
auto& ammoCache = *new std::map<pack::ResourceId,GunVisual>;
auto& materials = *new std::array<std::optional<mce::MaterialPtr>, MaterialCount>;
std::set<pack::ResourceId> loggedPbrTextures; // guarded by cacheMutex

// Refit screen 3D view (Java FirstPersonRenderGunEvent REFIT_OPENING_DYNAMICS). Render thread, under cacheMutex.
struct RefitFrame {
    model::refitview::Snapshot state;
    float opening = 0; // smoothed 0..1; 0 means the closed code path, exactly
    bool  active() const { return opening > 0; }
};
struct RefitSmoothing {
    using Clock = std::chrono::steady_clock;
    model::AimDynamics dynamics{1.f, 1.2f, .5f};
    std::optional<Clock::time_point> at;
    bool running = false, loggedOpen = false;
    int  loggedTo = model::refitview::None;
    Clock::time_point summaryAt = Clock::now();
    uint64_t frames = 0;
} refitSmoothing;

RefitFrame refitFrame() {
    using Clock = RefitSmoothing::Clock;
    auto  now   = Clock::now();
    auto& s     = refitSmoothing;
    auto  state = model::refitview::controller().advance(
        std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()).count());
    if (!state.active() && !s.running) return {state, 0};
    if (!s.running) {
        s.dynamics.reset(0);
        s.at = {};
        s.running = true;
        s.summaryAt = now;
        s.frames = 0;
    }
    double dt = s.at ? std::chrono::duration<double>(now - *s.at).count() : 0;
    s.at = now;
    float value = std::clamp(s.dynamics.update(state.active() ? state.opening : 0.f, dt), 0.f, 1.f);
    if (!state.active() && value < .001f) {
        // The smoothed tail has finished: from here on the output is the unmodified placement.
        s.running = false;
        s.at = {};
        s.loggedOpen = false;
        s.loggedTo = model::refitview::None;
        value = 0;
    }
    return {state, value};
}

void logRefitFrame(RefitFrame const& refit, pack::ResourceId const& gun) {
    auto& s = refitSmoothing;
    if (s.loggedOpen != refit.state.open) {
        s.loggedOpen = refit.state.open;
        logger().info("[refit-view] {} gun={}", refit.state.open ? "opening" : "closing", gun.toString());
    }
    if (refit.state.to != s.loggedTo) {
        logger().info("[refit-view] view {} -> {} gun={}", s.loggedTo, refit.state.to, gun.toString());
        s.loggedTo = refit.state.to;
    }
    ++s.frames;
    auto now = std::chrono::steady_clock::now();
    if (now - s.summaryAt >= std::chrono::seconds(1)) {
        logger().info("[refit-view] frames={} open={} rawOpening={:.3f} opening={:.3f} from={} to={} transition={:.3f} handsHidden=true gun={}",
            s.frames, refit.state.open, refit.state.opening, refit.opening, refit.state.from, refit.state.to,
            refit.state.transition, gun.toString());
        s.summaryAt = now;
        s.frames = 0;
    }
}

int   loggedRevision = -1;
std::optional<model::RenderResourceKey> resourceKey;
uint64_t resourceSerial = 0;
uint64_t firstPersonResourceSerial = 0;
std::optional<uint64_t> firstPersonAttachmentDrawSerial, firstPersonAmmoDrawSerial;
std::optional<uint64_t> firstPersonOffhandSerial, firstPersonOffhandProbeSerial;
std::optional<uint64_t> firstPersonObjectProbeSerial, firstPersonOffhandFailureSerial;
thread_local bool inNativeFirstPersonRender = false;
thread_local std::optional<glm::mat4> nativeFirstPersonBase;
thread_local std::optional<glm::mat4> nativeFirstPersonBaseInv;
std::optional<uint64_t> firstPersonSmokeSerial;
std::optional<uint64_t> thirdPersonDrawSerial, thirdPersonPaperDollDrawSerial, thirdPersonFallbackSerial;
std::optional<uint64_t> thirdPersonOffhandDrawSerial;
std::optional<uint64_t> thirdPersonHotbarDrawSerial;
std::optional<uint64_t> paperDollSlungDrawSerial, paperDollSlungFailureSerial;
thread_local int paperDollSlungDepth = 0;
std::optional<uint64_t> thirdPersonAttachmentDrawSerial, thirdPersonAmmoDrawSerial;
std::optional<uint64_t> thirdPersonLaserSerial, thirdPersonLaserFailureSerial, thirdPersonNonHandSerial;
std::optional<uint64_t> droppedItemDrawSerial, droppedItemFailureSerial;
std::optional<uint64_t> itemFrameDrawSerial, itemFrameFailureSerial;
std::optional<pack::ResourceId> lastFovGun;
pack::RenderAttachments lastWindowAttachments{};
pack::RenderAttachments lastWindowSlotAdapters{};
uint64_t textureSerial = 0;
int boundSampler=-1;
struct RenderCounters {
    std::chrono::steady_clock::time_point start = std::chrono::steady_clock::now();
    uint64_t hooks = 0, builds = 0, draws = 0, poseChanges = 0, invalidMeshes = 0;
    uint64_t lastPose = 0, lastMesh = 0, animationFrame = 0;
    int path=-1;
    uint64_t cacheHits=0,cacheMisses=0,frames=0,armDraws=0;
    double totalMs=0,maxMs=0,prepareMs=0,drawMs=0;
    SkinEvaluationMetrics skin;
    size_t warmFrames=0;
    double warmMs=0,warmMax=0,warmPrepare=0,warmDraw=0;
    size_t scopeFrames=0,scopeUploads=0,scopeMaxUploads=0;
    std::array<double,6> scopeMs{},scopeMaxMs{};
} counters;
bool waitingForResources = false;
uint64_t boundPackGeneration=0;
model::muzzle::OffsetCache muzzleOffsetCache; // guarded by cacheMutex, read-only public accessor
auto& muzzleMaterials=*new std::array<std::optional<mce::MaterialPtr>,2>;
model::muzzle::ResolutionDiagnostic muzzleResolutionDiagnostic; // guarded by cacheMutex
model::muzzle::LayerDiagnostic muzzleLayerDiagnostic; // guarded by cacheMutex; not persisted
model::muzzle::ResolutionDiagnostic muzzleRtxDrawDiagnostic; // guarded by cacheMutex; once per world

struct LaserResources {
    struct MeshEntry {
        std::pair<uint32_t, bool> key;
        mce::Mesh mesh;
    };
    std::list<MeshEntry> meshes; // most recently drawn first
    std::unique_ptr<ResourceLocation> location;
    std::weak_ptr<mce::TextureGroup> owner;
    TextureVariant texture;
    std::optional<mce::MaterialPtr> additiveMaterial;
    bool failed = false;
    bool loggedSubmission = false;
};
auto& laserResources = *new LaserResources;

void releaseVisual(GunVisual& visual) {
    if (visual.muzzleAsset) releaseVisual(*visual.muzzleAsset);
    visual.muzzleAsset.reset(); visual.muzzle.clear();
    if (visual.shellAsset) releaseVisual(*visual.shellAsset);
    visual.shellAsset.reset(); visual.shells.clear(); visual.thirdPersonShells.clear();
    visual.mesh.reset();
    visual.windowMeshes.clear();
    visual.windowBatch.reset();
    visual.windowSource.clear();
    for (auto& variant:visual.rigidMeshes) variant.clear();
    visual.texture={}; visual.cutoutTexture={}; visual.energyTexture={};
    auto owner=visual.textureOwner.lock();
    if (owner && visual.energyLocation) owner->unloadTexture(*visual.energyLocation,false);
    if (owner && visual.cutoutLocation) owner->unloadTexture(*visual.cutoutLocation,false);
    if (owner && visual.textureLocation) owner->unloadTexture(*visual.textureLocation,false);
    if (owner) {
        for (auto const& loc : visual.pbrLocations) owner->unloadTexture(*loc, false);
    }
    visual.pbrLocations.clear();
}

void releaseFirstPersonResources(char const* reason) {
    muzzleOffsetCache.clear();
    for (auto& material:muzzleMaterials) material.reset();
    releasePlayerArms(reason);
    lastWindowAttachments={};
    lastWindowSlotAdapters={};
    loggedRevision = -1;
    counters = {};
    waitingForResources = false;
}

// Caller holds cacheMutex. TexturePtr is released before asking its original group to
// unload the Raw resource.
void releaseGunVisuals(char const* reason) {
    laserResources.additiveMaterial.reset();
    laserResources.meshes.clear();
    laserResources.texture = {};
    if (auto owner = laserResources.owner.lock(); owner && laserResources.location) {
        owner->unloadTexture(*laserResources.location, false);
    }
    laserResources = {};
    for (auto& [id, visual] : cache) {
        releaseVisual(visual);
        logger().info("[gun-gpu] release {} world={} serial={} reason={}",id.display.toString(),
            resourceKey ? resourceKey->world : 0,resourceSerial,reason);
    }
    cache.clear();
    for (auto& [id,visual]:attachmentCache) releaseVisual(visual);
    attachmentCache.clear();
    for (auto& [id,visual]:adapterCache) releaseVisual(visual);
    adapterCache.clear();
    for (auto& [id,visual]:ammoCache) releaseVisual(visual);
    ammoCache.clear();
    loggedPbrTextures.clear();
    for (auto& slot : materials) slot.reset();
    resourceKey.reset();
}

void releaseResources(char const* reason) {
    releaseFirstPersonResources(reason);
    firstPersonResourceSerial = 0;
    releaseGunVisuals(reason);
}

constexpr auto resourceChange = "world/pipeline/resource-owner/sampling change";

model::RenderResourceKey gunResourceKey(IClientInstance& client, uint64_t world, void const* textures, void const* buffers) {
    auto* frameBuilder = renderDragonFrameBuilder();
    int lighting = frameBuilder && frameBuilder->isRayTracingEnabled() ? 1
        : frameBuilder && frameBuilder->isDeferredEnabled() ? 2 : 0;
    return {world, reinterpret_cast<uintptr_t>(&client), reinterpret_cast<uintptr_t>(textures),
        reinterpret_cast<uintptr_t>(buffers), reinterpret_cast<uintptr_t>(frameBuilder), lighting};
}

void bindGunVisuals(model::RenderResourceKey const& key, int requestedSampler, uint64_t packGeneration) {
    if (resourceKey && *resourceKey == key && boundSampler == requestedSampler && boundPackGeneration == packGeneration) return;
    releaseGunVisuals(resourceChange);
    resourceKey = key;
    boundSampler = requestedSampler;
    boundPackGeneration = packGeneration;
    ++resourceSerial;
    logger().info("[gun-gpu] bind world={} serial={} rtx={} deferred={}", key.world, resourceSerial,
        key.lighting == 1, key.lighting == 2);
}

BedrockTexture& uploadGunImage(mce::TextureGroup& group,ResourceLocation const& location,mce::Image&& image) {
    cg::ImageBuffer buffer(std::move(image)); // one decoded image, no mip chain
    if (boundSampler==0) return group.uploadTexture(location,std::move(buffer));
    mce::TextureContainer container(std::move(buffer),static_cast<mce::AllowDroppingMips>(0));
    auto previousMips=container.mDescription->mMipCount;
    container.mDescription->mMipCount=1;
    auto& texture=group.uploadTexture(location,std::move(container),"tacz single-mip gun");
    std::shared_ptr<BedrockTextureData> data=texture.mBedrockTextureData;
    logger().info("[gun-sampling] upload={} mode=1 inputMips={} requestedMips=1 nativeMetadataMips={} (filter/address are material-owned; GPU sampler not inferred)",
        resourceSerial,previousMips,data ? data->mTextureDescription->mMipCount : 0);
    return texture;
}

using PbrConverter = std::vector<uint8_t> (*)(std::span<uint8_t const>, int, int);

std::shared_ptr<BedrockTextureData> uploadPbrCompanion(
    mce::TextureGroup& group, GunVisual& visual, pack::ResourceId const& sourceId, std::string const& runtimeName,
    std::string_view labSuffix, std::string_view bedrockSuffix, PbrConverter convert
) {
    try {
        auto const& packs = TaczMod::getInstance().gunPacks();
        auto png = packs.readFile(model::pbrCompanionAssetPath(sourceId, labSuffix), pack::ResourceLookup::Direct);
        if (!png) return {};
        if (png->empty() || png->size() > static_cast<size_t>(std::numeric_limits<int>::max())) {
            throw std::runtime_error("invalid companion PNG size");
        }

        int width = 0, height = 0;
        std::unique_ptr<stbi_uc, decltype(&stbi_image_free)> decoded(
            stbi_load_from_memory(reinterpret_cast<stbi_uc const*>(png->data()), static_cast<int>(png->size()),
                &width, &height, nullptr, 4), stbi_image_free);
        if (!decoded) throw std::runtime_error(stbi_failure_reason());

        std::span<uint8_t const> rgba(decoded.get(), static_cast<size_t>(width) * height * 4);
        auto converted = convert(rgba, width, height);
        if (converted.empty()) return {};

        mce::Image image(static_cast<uint32>(width), static_cast<uint32>(height),
            mce::ImageFormat::RGBA8Unorm, mce::ImageUsage::Data);
        image.mAlphaUsage = mce::AlphaUsage::Data;
        image.setRawImage(mce::Blob(converted.data(), converted.size()));
        auto locationName = runtimeName;
        locationName.append(bedrockSuffix);
        visual.pbrLocations.push_back(
            std::make_unique<ResourceLocation>(Core::PathView(locationName), ResourceFileSystem::Raw));
        return uploadGunImage(group, *visual.pbrLocations.back(), std::move(image)).mBedrockTextureData;
    } catch (std::exception const& e) {
        logger().warn("[gun-pbr] id={} suffix={} {}", sourceId.toString(), labSuffix, e.what());
    }
    return {};
}

// Decodes a pack PNG and uploads it under a Raw (in-memory) resource location.
bool uploadTexture(
    IClientInstance& client, std::string const& png, std::string const& name, GunVisual& visual,
    std::optional<pack::ResourceId> pbrSourceId = std::nullopt
) {
    int   w = 0, h = 0, channels = 0;
    auto* pixels = stbi_load_from_memory(
        reinterpret_cast<stbi_uc const*>(png.data()),
        static_cast<int>(png.size()),
        &w,
        &h,
        &channels,
        4
    );
    if (!pixels) {
        logger().warn("Texture {} is not a valid PNG: {}", name, stbi_failure_reason());
        return false;
    }
    std::unique_ptr<stbi_uc,decltype(&stbi_image_free)> decoded(pixels,stbi_image_free);
    auto rgba=std::span<uint8_t const>(pixels,static_cast<size_t>(w)*h*4);
    auto classes=model::rigidGroupAlpha(visual.rigid.groups,rgba,w,h);
    for (size_t i=0;i<visual.rigid.groups.size();++i) {
        auto kind=classes[i];
        visual.alphaClasses.push_back(kind);
        (kind==model::AlphaClass::Opaque ? visual.opaqueGroups : visual.alphaGroups).push_back(i);
    }
    mce::Image image(static_cast<uint32>(w), static_cast<uint32>(h), mce::ImageFormat::RGBA8Unorm, mce::ImageUsage::SRGB);
    image.mAlphaUsage = mce::AlphaUsage::Transparent;
    image.setRawImage(mce::Blob(pixels, static_cast<size_t>(w) * static_cast<size_t>(h) * 4));

    auto group = client.getTextureGroup();
    if (!group) return false;
    auto runtimeName = fmt::format("tacz/runtime/{}/{}/{}/{}", resourceKey->world, resourceSerial, ++textureSerial, name);
    visual.textureLocation = std::make_unique<ResourceLocation>(Core::PathView(runtimeName), ResourceFileSystem::Raw);
    auto& texture          = uploadGunImage(*group,*visual.textureLocation,std::move(image));
    visual.textureOwner = group;
    bool fractional=std::find(visual.alphaClasses.begin(),visual.alphaClasses.end(),model::AlphaClass::Fractional)!=visual.alphaClasses.end();
    BedrockTexture* masked = nullptr;
    if (fractional) {
        std::vector<uint8_t> mask(rgba.begin(),rgba.end());
        model::javaCutoutMask(mask);
        mce::Image cutout(static_cast<uint32>(w),static_cast<uint32>(h),mce::ImageFormat::RGBA8Unorm,mce::ImageUsage::SRGB);
        cutout.mAlphaUsage=mce::AlphaUsage::Transparent;
        cutout.setRawImage(mce::Blob(mask.data(),mask.size()));
        auto cutoutName=runtimeName+"/java-cutout";
        visual.cutoutLocation=std::make_unique<ResourceLocation>(Core::PathView(cutoutName),ResourceFileSystem::Raw);
        masked=&uploadGunImage(*group,*visual.cutoutLocation,std::move(cutout));
    }
    if (pbrSourceId) {
        auto normal = uploadPbrCompanion(*group, visual, *pbrSourceId, runtimeName,
            "_n", "_normal", model::convertLabPbrNormalToBedrock);
        auto mers = uploadPbrCompanion(*group, visual, *pbrSourceId, runtimeName,
            "_s", "_mer", model::convertLabPbrSpecularToMers);
        if (normal) {
            texture.mBedrockNormalTextureData = normal;
            if (masked) masked->mBedrockNormalTextureData = normal;
        }
        if (mers) {
            texture.mBedrockMERSTextureData = mers;
            if (masked) masked->mBedrockMERSTextureData = mers;
        }
        if ((normal || mers) && loggedPbrTextures.insert(*pbrSourceId).second) {
            logger().info("[gun-pbr] attached id={} normal={} mers={}", pbrSourceId->toString(), bool(normal), bool(mers));
        }
    }
    visual.texture = mce::TexturePtr(texture, *visual.textureLocation, cg::TextureSetLayerType::Color);
    if (masked) visual.cutoutTexture=mce::TexturePtr(*masked,*visual.cutoutLocation,cg::TextureSetLayerType::Color);
    else visual.cutoutTexture=visual.texture;
    logger().info("[gun-alpha] {} displayTransparency={} fullyOpaqueGroups={} alphaGroups={} fractionalGroups={} JavaCutoutThreshold=.1 maskUploaded={} (backend filtering/RTX acceptance pending)",
        name,visual.enableTransparency,visual.opaqueGroups.size(),visual.alphaGroups.size(),
        std::count(visual.alphaClasses.begin(),visual.alphaClasses.end(),model::AlphaClass::Fractional),fractional);
    logger().info("[gun-gpu] create {} ({}x{}) world={} serial={} group={}", name, w, h,
        resourceKey->world, resourceSerial, fmt::ptr(group.get()));
    return true;
}

// Baked vertices -> buffered quad mesh. With `twoSided` every quad is emitted a second time
// with reversed winding, so face culling cannot hide the model.
void inspectCachedMesh(mce::Mesh const& mesh,int bone,std::string const& name,glm::vec3 origin) {
    std::array<unsigned char,110> layout{};
    std::memcpy(layout.data(),&mesh.mVertexLayout,layout.size());
    auto word=[&](size_t at) { uint16_t v; std::memcpy(&v,layout.data()+at,2); return v; };
    size_t stride=word(0x20),position=word(2),end=stride;
    for (size_t f=1;f<15;++f) if ((word(0)&(1u<<f)) && word(2+2*f)>position) end=std::min<size_t>(end,word(2+2*f));
    size_t slot=end>=position ? end-position : 0;
    auto const& raw=mesh.mRawData.get();
    logger().info("[gun-packed-cache] bone={} name={} positionSlotBytes={} stride={} split={} rawBytes={} origin=({},{},{})",
        bone,name,slot,stride,layout[0x6c],raw.size(),origin.x,origin.y,origin.z);
    if (layout[0x6c] || (slot!=8 && slot!=12) || !stride || position+slot>stride) return;
    for (size_t i=0;i<4 && raw.size()>=stride*(i+1);++i) {
        glm::vec3 p;
        for (size_t axis=0;axis<3;++axis) {
            if (slot==8) { uint16_t h; std::memcpy(&h,raw.data()+stride*i+position+axis*2,2); p[axis]=glm::unpackHalf1x16(h); }
            else std::memcpy(&p[axis],raw.data()+stride*i+position+axis*4,4);
        }
        logger().info("[gun-packed-position] bone={} i={} packedLocal=({},{},{}) restoredLocal=({},{},{}) format={}",
            bone,i,p.x,p.y,p.z,p.x+origin.x,p.y+origin.y,p.z+origin.z,slot==8 ? "half4" : "float3");
    }
}
mce::Mesh uploadMesh(ScreenContext& screen, std::span<model::Vertex const> vertices, bool twoSided,uint& uploadedCount,
    float* uploadDelta=nullptr,double* bufferedEndMs=nullptr,bool trackFirstPerson=true) {
    // Gun-only upload/cache boundary; Java UVs stay untouched in GeoModel and
    // rigid groups. Arms have a separate uploader. No per-frame default rebuild.
    auto safeVertices=model::packedRepeatUVQuads(vertices);
    vertices=safeVertices;
    uploadedCount=static_cast<uint>(vertices.size()*(twoSided ? 2 : 1));
    Tessellator batch(screen.tessellator.mBufferResourceService);
    batch.begin({}, mce::PrimitiveMode::QuadList, static_cast<int>(vertices.size() * (twoSided ? 2 : 1)), false);
    batch.color(1.f, 1.f, 1.f, 1.f);
    auto emit = [&](model::Vertex const& v, float normalSign) {
        batch.mNextUV[0]  = v.uv;
        batch.mNextNormal = glm::vec4(v.normal * normalSign, 0.f);
        batch.vertex(v.pos.x, v.pos.y, v.pos.z);
    };
    for (size_t q = 0; q + 4 <= vertices.size(); q += 4) {
        for (size_t k = 0; k < 4; ++k) emit(vertices[q + k], 1.f);
        if (twoSided) {
            for (size_t k = 4; k-- > 0;) emit(vertices[q + k], -1.f);
        }
    }
    auto const& data = batch.mMeshData.get();
    if (uploadDelta) *uploadDelta=-1;
    if (debug::meshDiagnostics && uploadDelta) {
        auto const& positions=data.mPositions.get();
        size_t expected=vertices.size()*(twoSided ? 2 : 1);
        *uploadDelta=positions.size()==expected ? 0.f : -1.f;
        if (*uploadDelta==0) for (size_t i=0;i<positions.size();++i) {
            size_t quad=i/(twoSided ? 8 : 4), corner=i%(twoSided ? 8 : 4);
            size_t source=quad*4+(corner<4 ? corner : 7-corner);
            for (int axis=0;axis<3;++axis) *uploadDelta=std::max(*uploadDelta,std::abs(positions[i][axis]-vertices[source].pos[axis]));
        }
    }
    auto endStart=bufferedEndMs ? std::chrono::steady_clock::now() : std::chrono::steady_clock::time_point{};
    auto mesh=batch.end(Tessellator::UploadMode::Buffered, "tacz gun", SupplementaryFieldAutoGenerationMode{});
    if (bufferedEndMs) *bufferedEndMs+=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-endStart).count();
    if (debug::meshDiagnostics) {
        // Read-only 1.26.51 layout evidence; never construct/mutate the SDK's
        // empty VertexLayout placeholder. Bounds-check before inspecting raw bytes.
        std::array<unsigned char,110> layout{};
        std::memcpy(layout.data(),&mesh.mVertexLayout,layout.size());
        auto word=[&](size_t at) { uint16_t value; std::memcpy(&value,layout.data()+at,2); return value; };
        auto const& raw=mesh.mRawData.get();
        size_t offset=word(0xa),stride=word(0x20);
        size_t positionEnd=stride,positionOffset=word(2);
        for (size_t field=1;field<15;++field) if ((word(0)&(1u<<field)) && word(2+2*field)>positionOffset)
            positionEnd=std::min<size_t>(positionEnd,word(2+2*field));
        logger().info("[gun-packed] rawBytes={} stride={} UV0offset={} positionSlotBytes={} splitStream={} sourceVertices={} uploadedVertices={} (read-only CPU packed bytes, not GPU capture)",
            raw.size(),stride,offset,positionEnd>=positionOffset ? positionEnd-positionOffset : 0,layout[0x6c],safeVertices.size(),uploadedCount);
        if (!layout[0x6c] && (word(0)&0x10) && offset+4<=stride && stride && raw.size()>=stride*std::min<size_t>(8,uploadedCount)) {
            for (size_t i=0;i<std::min<size_t>(4,safeVertices.size());++i) {
                uint16_t u,v;
                std::memcpy(&u,raw.data()+stride*i+offset,2); std::memcpy(&v,raw.data()+stride*i+offset+2,2);
                logger().info("[gun-packed-UV] i={} CPU=({}, {}) words=({}, {}) expected=({}, {}) decode=({}, {})",
                    i,safeVertices[i].uv.x,safeVertices[i].uv.y,u,v,model::packUV16(safeVertices[i].uv.x),model::packUV16(safeVertices[i].uv.y),u/65535.,v/65535.);
            }
        }
    }
    if (trackFirstPerson) ++counters.builds;
    return mesh;
}
void buildMesh(ScreenContext& screen,GunVisual& visual,bool twoSided) {
    visual.meshTwoSided=twoSided;
    visual.mesh.emplace(uploadMesh(screen,visual.vertices,twoSided,visual.vertexCount,&visual.diagnostics.uploadDelta));
}
void ensureRigidMeshes(ScreenContext& screen,GunVisual& visual,bool twoSided,bool trackFirstPerson=true) {
    size_t variant=twoSided ? 1 : 0;
    if (visual.rigidReady[variant]) return;
    auto start=std::chrono::steady_clock::now();
    auto& meshes=visual.rigidMeshes[variant];
    meshes.clear(); meshes.reserve(visual.rigid.groups.size());
    size_t vertices=0;
    for (auto const& group:visual.rigid.groups) {
        if (debug::meshDiagnostics) logger().info("[gun-packed-group] bone={} name={} sourceVertices={}",group.bone,
            visual.model.bones[static_cast<size_t>(group.bone)%visual.model.bones.size()].name,group.vertices.size());
        auto gpu=std::make_unique<GunVisual::GroupMesh>(); // stable address, never moved/re-emplaced after drawing
        gpu->origin=model::localMeshOrigin(group.vertices);
        auto local=group.vertices;
        if (gpu->origin!=glm::vec3(0)) for (auto& v:local) v.pos-=gpu->origin;
        gpu->mesh.emplace(uploadMesh(screen,local,twoSided,gpu->count,nullptr,nullptr,trackFirstPerson));
        vertices+=gpu->count;
        meshes.push_back(std::move(gpu));
    }
    visual.rigidReady[variant]=true;
    logger().info("[gun-rigid-build] world={} serial={} groups={} vertices={} twoSided={} CPU={:.3f} ms staticLocalHash={:016x} (one upload per group/variant/resource scope)",
        resourceKey->world,resourceSerial,meshes.size(),vertices,twoSided,
        std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count(),visual.localHash);
}

GunVisual* visualFor(IClientInstance& client, pack::ResourceId const& gunId, bool trackFirstPerson = true,
    std::optional<pack::ResourceId> const& displayOverride = std::nullopt, std::optional<int> hotbarSlot = std::nullopt) {
    auto const& packs = TaczMod::getInstance().gunPacks();
    auto const* gun   = packs.gun(gunId);
    if (!gun) return nullptr;
    auto const* selected = displayOverride && *displayOverride != pack::ResourceId{"tacz", "default"}
        ? &*displayOverride : nullptr;
    auto const* display = selected ? packs.gunDisplay(*selected) : nullptr;
    if ((!display || !display->model || !display->texture) && gun->index.display) {
        selected = &*gun->index.display;
        display = packs.gunDisplay(*selected);
    }
    if (!display || !display->model || !display->texture) return nullptr;
    if (hotbarSlot && !display->hotbarShow.contains(*hotbarSlot)) return nullptr;
    auto const& displayId = *selected;

    auto [it, inserted] = cache.try_emplace(VisualKey{gunId,displayId,*display->model,*display->texture});
    GunVisual& visual   = it->second;
    if (trackFirstPerson) ++(inserted ? counters.cacheMisses : counters.cacheHits);
    if (!inserted) return visual.failed ? nullptr : &visual;

    try {
        auto modelText = packs.readFile(pack::assetPath(*display->model, "geo_models", ".json"),pack::ResourceLookup::Direct);
        if (!modelText) throw std::runtime_error("model file " + display->model->toString() + " not found");
        auto png = packs.readFile(pack::assetPath(*display->texture, "textures", ".png"),pack::ResourceLookup::Direct);
        if (!png) throw std::runtime_error("texture file " + display->texture->toString() + " not found");

        visual.model     = model::parseGeoModel(pack::parseJsonText(*modelText));
        visual.thirdPersonScale=display->transformScale.thirdperson;
        visual.groundScale=display->transformScale.ground;
        visual.fixedScale=display->transformScale.fixed;
        visual.offhandShow = display->offhandShow;
        visual.hotbarShow = display->hotbarShow;
        visual.shellWindows=model::shell::windows(visual.model);
        visual.shellSettings=display->shell;
        visual.muzzleSettings=display->muzzleFlash;
        visual.muzzleBone=visual.model.find("muzzle_flash");
        visual.laserBone = model::laser::gunLaserBone(visual.model);
        visual.laserConfig = gun::laser::configOf(display->raw);
        visual.enableTransparency=display->enableTransparency;
        visual.idleModelFov=display->modelFov;
        visual.zoomModelFov=display->zoomModelFov;
        visual.ads=display->ads;
        auto const& geo  = visual.model;
        visual.armPaths = {geo.path(geo.find("lefthand_pos")), geo.path(geo.find("righthand_pos"))};
        visual.transform = model::firstPersonIdleTransform(geo);
        visual.idleView = model::positioningInverse(geo, geo.path(geo.find("idle_view")));
        int iron = geo.find("iron_view");
        visual.ironView = iron >= 0 ? model::positioningInverse(geo, geo.path(iron)) : visual.idleView;
        if (iron < 0) logger().warn("[ads] {} has no iron_view; retaining idle placement", displayId.toString());
        std::string missingRefit;
        for (int type = model::refitview::None; type < model::refitview::SlotCount; ++type) {
            auto name = std::string(model::refitViewNode(type));
            int  node = geo.find(name);
            // A missing node is an empty path, which is the identity matrix, as in Java.
            auto view = model::positioningInverse(geo, geo.path(node));
            (type < 0 ? visual.refitWhole : visual.refitViews[static_cast<size_t>(type)]) = view;
            if (node < 0) missingRefit += (missingRefit.empty() ? "" : ", ") + name;
        }
        if (!missingRefit.empty()) logger().info("[refit-view] {} has no {}; those views use the identity placement (Java behaviour)", displayId.toString(), missingRefit);
        visual.rigid=model::compileRigidGunModel(geo);
        visual.localHash=14695981039346656037ull;
        for (auto const& group:visual.rigid.groups) {
            visual.localHash^=model::positionHash(group.vertices); visual.localHash*=1099511628211ull;
        }
        logger().info("Gun model {}: {} bones, {} rigid groups; model={} texture={}",displayId.toString(),geo.bones.size(),
            visual.rigid.groups.size(),display->model->toString(),display->texture->toString());
        if (!uploadTexture(client, *png, display->texture->ns + "/" + display->texture->path, visual, *display->texture)) {
            throw std::runtime_error("texture upload failed");
        }
        return &visual;
    } catch (std::exception const& e) {
        logger().error("Cannot render gun display {}: {}", displayId.toString(), e.what());
    }
    visual.failed = true;
    return nullptr;
}

GunVisual* shellAssetFor(ScreenContext& screen,IClientInstance& client,GunVisual& gun,pack::ResourceId const& gunId) {
    if (gun.shellAssetAttempted) return gun.shellAsset && !gun.shellAsset->failed ? gun.shellAsset.get() : nullptr;
    gun.shellAssetAttempted=true;
    auto const& packs=TaczMod::getInstance().gunPacks();
    bool gpuStarted=false;
    try {
        auto loaded=pack::loadShellAssets(packs,gunId);
        gun.shellAsset=std::make_unique<GunVisual>();
        auto& asset=*gun.shellAsset;
        asset.model=std::move(loaded.model);
        asset.vertices=model::bake(asset.model,[](auto const&,auto const*) { return model::Visit::Draw; });
        if (asset.vertices.empty()) throw std::runtime_error("empty shell mesh");
        // Generic ammo geometry: no gun functional bones/additional magazine instancing.
        asset.rigid.groups.push_back({-1,false,asset.vertices});
        gpuStarted=true;
        if (!uploadTexture(client,loaded.png,"shell/"+loaded.textureId.ns+"/"+loaded.textureId.path,asset,loaded.textureId))
            throw std::runtime_error("shell texture upload failed");
        buildMesh(screen,asset,false); // immutable shared mesh, no per-instance/frame upload
        if (!asset.mesh || !asset.mesh->isValid()) throw std::runtime_error("invalid shell GPU mesh");
        return &asset;
    } catch (std::exception const& e) {
        if (gun.shellAsset) gun.shellAsset->failed=true;
        if (gpuStarted) logger().error("[shell-backend-open] gun={} {}; backend acceptance blocked",gunId.toString(),e.what());
        else logger().info("[shell-unavailable] gun={} {}; no substitute shell",gunId.toString(),e.what());
        return nullptr;
    }
}

MovingBlockActorRenderer* movingBlockRenderer(IClientInstance& client) {
    auto& dispatcher = client.getBlockEntityRenderDispatcher();
    return static_cast<MovingBlockActorRenderer*>(dispatcher.mRenderers.get()[BlockActorRendererId::MovingBlock].get());
}

mce::MaterialPtr const* gunMaterial(int index, ItemInHandRenderer& renderer, IClientInstance& client) {
    if (index < 0 || index >= MaterialCount) return nullptr;
    auto& slot = materials[index];
    if (!slot) {
        switch (index) {
        case 0:
            // TACZ draws guns with entityCutout (alpha test).
            slot.emplace(mce::RenderMaterialGroup::common(), HashedString{"entity_alphatest"});
            break;
        case 1:
            slot.emplace(renderer.mEntityMaterial.get());
            break;
        case 2:
            slot.emplace(renderer.mStaticMaterial.get());
            break;
        case 3:
            slot.emplace(renderer.mMatAlphaBlock.get());
            break;
        case 4:
            slot.emplace(mce::RenderMaterialGroup::common(), HashedString{"debug"});
            break;
        case 5:
            slot.emplace(mce::RenderMaterialGroup::switchable(), HashedString{"holo_hand_pointer"});
            break;
        case 6:
        case 7:
            if (auto* selected=model::heldMaterial(renderer,resourceKey->lighting,index==7,
                [&](bool blend) -> mce::MaterialPtr const* {
                    auto* moving=movingBlockRenderer(client);
                    if (!moving) return nullptr;
                    auto layer=blend ? BlockRenderLayer::RenderlayerBlend : BlockRenderLayer::RenderlayerAlphatest;
                    return &moving->mBlockMaterials[static_cast<int>(layer)].get();
                })) {
                slot.emplace(*selected);
            } else {
                // The default constructor is not exported; an unknown name gives an empty material.
                slot.emplace(mce::RenderMaterialGroup::common(), HashedString{"tacz_missing_material"});
            }
            break;
        }
    }
    return slot->mRenderMaterialInfoPtr ? &*slot : nullptr;
}

std::string str(glm::vec3 v) { return fmt::format("({:.3f}, {:.3f}, {:.3f})", v.x, v.y, v.z); }

std::string str(glm::mat4 const& m) {
    std::string out;
    for (int row = 0; row < 4; ++row) {
        out += fmt::format("[{:.3f} {:.3f} {:.3f} {:.3f}]", m[0][row], m[1][row], m[2][row], m[3][row]);
    }
    return out;
}

// Pops a pushed matrix (the MatrixStackRef destructor is not relied on; see Lamium CellMesh).
void pop(MatrixStack::MatrixStackRef& ref) {
    ref.stack->_isDirty = true;
    if (ref.stack->sortOrigin->has_value() && (ref.stack->stack->size() - 1) <= ref.stack->sortOrigin->value()) {
        ref.stack->sortOrigin->reset();
    }
    ref.stack->stack->pop_back();
    ref.mat   = nullptr;
    ref.stack = nullptr;
}

bool drawRigidGroup(ScreenContext& screen, model::BoneFrame const& frame, int bone, GunVisual::GroupMesh const& mesh,
    mce::MaterialPtr const& material, TextureVariant const& texture) {
    if (!model::drawableRigidBone(frame, bone)) return false;
    auto matrix = screen.camera.worldMatrixStack->push(false);
    matrix.stack->_isDirty = true;
    matrix.mat->_m = matrix.mat->_m.get() * model::localMeshMatrix(frame.world[bone], mesh.origin);
    try {
        mesh.mesh->renderMesh(screen, material, texture, 0, mesh.count, OffscreenCaptureDescription{}, nullptr);
    } catch (...) { pop(matrix); throw; }
    pop(matrix);
    return true;
}

void drawShells(ItemInHandRenderer& renderer,BaseActorRenderContext& context,GunVisual& gun,
    anim::Snapshot const& pose,glm::mat4 const& base,glm::mat4 const& correction,int materialIndex) {
    gun.thirdPersonShells.clear();
    gun.shells.begin({pose.world,pose.shellEpoch,resourceSerial,pose.dimension});
    auto requests=anim::takeShellRequests(pose.world,pose.shellEpoch);
    if (!requests) { gun.shells.clear(); return; } // old published pose after a selection/session clear
    if (!gun.shellSettings || !model::shell::valid(*gun.shellSettings)) { gun.shells.clear(); return; }
    auto const& settings=*gun.shellSettings;
    int64_t now=shellWallMillis();
    gun.shells.expire(settings,now);
    if (requests->empty() && gun.shells.entries.empty()) return;
    auto& screen=context.mScreenContext;
    auto* asset=shellAssetFor(screen,context.mClientInstance,gun,*pose.gun);
    now=shellWallMillis(); // first GPU/asset preparation must not restart or pause the lifetime
    for (auto const& request:*requests) {
        bool locator=request.window>=0 && static_cast<size_t>(request.window)<gun.shellWindows.size();
        int bone=locator ? gun.shellWindows[request.window] : -1;
        // gunVisibility deliberately hides the locator's own cubes. Its PARENT
        // visibility governs the functional renderer, not that artificial hide.
        if (bone<0) continue;
        bool spawned=gun.shells.enqueue(request,asset!=nullptr);
        if (request.diagnostic && !spawned) logger().info("[shell-capture] gun={} locator={} requestMs={} status=no-assets origin=unresolved",
            pose.gun->toString(),request.window,request.at);
    }
    gun.shells.expire(settings,now); // delayed first render never revives an expired request
    if (!asset) return;
    for (auto const& [window,queue]:gun.shells.entries) {
        int bone=gun.shellWindows[window];
        if (!gun.frame.parentVisible[bone]) continue;
        auto captured=gun.modelView*gun.frame.world[bone];
        for (auto const& shell:queue) if (!shell.captured && shell.request.diagnostic) {
            auto projectedView=correction*captured[3];
            auto view=glm::vec3(projectedView)/(projectedView.w!=0 ? projectedView.w : 1.f);
            auto world=glm::vec3(base*glm::vec4(view,1))+screen.camera.mPosition.get();
            logger().info("[shell-capture] gun={} locator={} requestMs={} captureMs={} viewOrigin=({:.6f},{:.6f},{:.6f}) worldOrigin=({:.6f},{:.6f},{:.6f}) lifetimeMs={}",
                pose.gun->toString(),window ? "shell_"+std::to_string(window) : "shell",shell.request.at,now,
                view.x,view.y,view.z,world.x,world.y,world.z,model::shell::lifetime(settings));
        }
        gun.shells.capture(window,captured);
    }
    // ShellRender always uses entityCutout, even for a translucent gun display.
    int cutoutIndex=materialIndex==7 ? 6 : materialIndex;
    auto const* material=gunMaterial(cutoutIndex,renderer,context.mClientInstance);
    if (!material || !asset->mesh || !asset->mesh->isValid()) {
        if (!gun.shellBackendWarning) logger().error("[shell-backend-open] gun={} shell material/mesh unavailable; backend acceptance blocked",pose.gun->toString());
        gun.shellBackendWarning=true; return;
    }
    auto const& texture=(cutoutIndex==4 || cutoutIndex==5) ? TextureVariant{} : asset->cutoutTexture;
    for (auto const& [window,queue]:gun.shells.entries) for (auto const& shell:queue) {
        if (!shell.captured || !gun.frame.parentVisible[gun.shellWindows[window]]) continue;
        auto matrix=screen.camera.worldMatrixStack->push(false);
        matrix.stack->_isDirty=true;
        matrix.mat->_m=base*model::shell::viewMatrix(correction,*shell.captured,settings,shell.request,shellWallMillis());
        try { asset->mesh->renderMesh(screen,*material,texture,0,asset->vertexCount,OffscreenCaptureDescription{},nullptr); }
        catch (...) { pop(matrix); throw; }
        pop(matrix);
    }
}

void drawThirdPersonShells(BaseActorRenderContext& context,GunVisual& gun,anim::Snapshot const& pose,
    model::BoneFrame const& tpFrame,glm::mat4 const& placement,mce::MaterialPtr const& cutout) {
    gun.shells.clear();
    if (!context.mImpl || !pose.gun) { gun.thirdPersonShells.clear(); return; }
    gun.thirdPersonShells.begin({pose.world,pose.shellEpoch,resourceSerial,pose.dimension});
    auto requests=anim::takeShellRequests(pose.world,pose.shellEpoch);
    if (!requests) { gun.thirdPersonShells.clear(); return; }
    if (!gun.shellSettings || !model::shell::valid(*gun.shellSettings)) { gun.thirdPersonShells.clear(); return; }
    auto const& settings=*gun.shellSettings;
    int64_t now=shellWallMillis();
    gun.thirdPersonShells.expire(settings,now);
    if (requests->empty() && gun.thirdPersonShells.entries.empty()) return;
    auto& screen=context.mScreenContext;
    auto* asset=shellAssetFor(screen,context.mClientInstance,gun,*pose.gun);
    now=shellWallMillis();
    for (auto const& request:*requests) {
        bool locator=request.window>=0 && static_cast<size_t>(request.window)<gun.shellWindows.size();
        int bone=locator ? gun.shellWindows[request.window] : -1;
        if (bone<0) continue;
        bool spawned=gun.thirdPersonShells.enqueue(request,asset!=nullptr);
        if (request.diagnostic && !spawned) logger().info("[3p-shell-capture] gun={} locator={} requestMs={} status=no-assets origin=unresolved",
            pose.gun->toString(),request.window,request.at);
    }
    gun.thirdPersonShells.expire(settings,now);
    if (!asset || !asset->mesh || !asset->mesh->isValid()) return;
    auto camera=context.mImpl->mCameraPosition.get();
    glm::vec3 camPos{camera.x,camera.y,camera.z};
    for (auto const& [window,queue]:gun.thirdPersonShells.entries) {
        int bone=gun.shellWindows[window];
        if (!tpFrame.parentVisible[bone]) continue;
        auto captured=model::shell::captureWorldPose(placement*tpFrame.world[bone],camPos);
        for (auto const& shell:queue) if (!shell.captured && shell.request.diagnostic) {
            auto origin=glm::vec3(captured[3]);
            logger().info("[3p-shell-capture] gun={} locator={} requestMs={} captureMs={} worldOrigin=({:.6f},{:.6f},{:.6f}) lifetimeMs={}",
                pose.gun->toString(),window ? "shell_"+std::to_string(window) : "shell",shell.request.at,now,
                origin.x,origin.y,origin.z,model::shell::lifetime(settings));
        }
        gun.thirdPersonShells.capture(window,captured);
    }
    for (auto const& [window,queue]:gun.thirdPersonShells.entries) for (auto const& shell:queue) {
        if (!shell.captured || !tpFrame.parentVisible[gun.shellWindows[window]]) continue;
        auto matrix=screen.camera.worldMatrixStack->push(false);
        matrix.stack->_isDirty=true;
        matrix.mat->_m=model::shell::worldMatrix(*shell.captured,camPos,settings,shell.request,shellWallMillis());
        try { asset->mesh->renderMesh(screen,cutout,asset->cutoutTexture,0,asset->vertexCount,OffscreenCaptureDescription{},nullptr); }
        catch (...) { pop(matrix); throw; }
        pop(matrix);
    }
}

GunVisual* muzzleAssetFor(ScreenContext& screen,IClientInstance& client,GunVisual& gun,pack::ResourceId const& gunId) {
    if (gun.muzzleAssetAttempted) return gun.muzzleAsset && !gun.muzzleAsset->failed ? gun.muzzleAsset.get() : nullptr;
    gun.muzzleAssetAttempted=true;
    bool gpuStarted=false;
    try {
        auto loaded=pack::loadMuzzleAssets(TaczMod::getInstance().gunPacks(),gunId);
        gun.muzzleAsset=std::make_unique<GunVisual>();
        auto& asset=*gun.muzzleAsset;
        asset.vertices=model::muzzle::slotVertices();
        asset.enableTransparency=true;
        asset.rigid.groups.push_back({-1,true,asset.vertices});
        gpuStarted=true;
        if (!uploadTexture(client,loaded.png,"muzzle/"+loaded.textureId.ns+"/"+loaded.textureId.path,asset))
            throw std::runtime_error("muzzle texture upload failed");
        int ew = 0, eh = 0, ech = 0;
        std::unique_ptr<stbi_uc, decltype(&stbi_image_free)> decodedEnergy(
            stbi_load_from_memory(reinterpret_cast<stbi_uc const*>(loaded.png.data()),
                static_cast<int>(loaded.png.size()), &ew, &eh, &ech, 4),
            stbi_image_free);
        if (auto group = client.getTextureGroup(); decodedEnergy && group) {
            std::vector<uint8_t> energyPixels(
                decodedEnergy.get(), decodedEnergy.get() + static_cast<size_t>(ew) * static_cast<size_t>(eh) * 4);
            model::muzzle::premultiplyEnergyRgba(energyPixels);
            mce::Image energyImage(static_cast<uint32_t>(ew), static_cast<uint32_t>(eh),
                mce::ImageFormat::RGBA8Unorm, mce::ImageUsage::SRGB);
            energyImage.mAlphaUsage = mce::AlphaUsage::Transparent;
            energyImage.setRawImage(mce::Blob(energyPixels.data(), energyPixels.size()));
            auto energyPath = fmt::format("tacz/runtime/{}/{}/{}/muzzle/{}/{}/energy",
                resourceKey->world, resourceSerial, ++textureSerial, loaded.textureId.ns, loaded.textureId.path);
            asset.energyLocation = std::make_unique<ResourceLocation>(Core::PathView(energyPath), ResourceFileSystem::Raw);
            auto& energyTex = uploadGunImage(*group, *asset.energyLocation, std::move(energyImage));
            asset.energyTexture = mce::TexturePtr(energyTex, *asset.energyLocation, cg::TextureSetLayerType::Color);
        }
        buildMesh(screen,asset,false);
        if (!asset.mesh || !asset.mesh->isValid()) throw std::runtime_error("muzzle GPU mesh invalid");
        return &asset;
    } catch (std::exception const& e) {
        if (gun.muzzleAsset) gun.muzzleAsset->failed=true;
        if (gpuStarted) logger().error("[muzzle-backend-open] gun={} {}; backend acceptance blocked",gunId.toString(),e.what());
        else logger().info("[muzzle-unavailable] gun={} {}; no substitute texture",gunId.toString(),e.what());
        return nullptr;
    }
}

mce::MaterialPtr const* muzzleMaterial(bool glow) {
    auto& material=muzzleMaterials[glow ? 1 : 0];
    if (!material) {
        // Native translucent + charged-creeper additive energy pass. Never substitute
        // another material on resolution failure; RTX uses a separate fixed cutout route.
        // User-approved native culling/alpha-test differences; do not mutate a
        // shared material or resolve these entity names from common.json again.
        material.emplace(model::muzzle::materialGroup<mce::RenderMaterialGroup>(),
            HashedString{model::muzzle::materialName(glow)});
        auto* info=material->mRenderMaterialInfoPtr.get();
        auto* native=info ? info->mPtr.get() : nullptr;
        auto uv=model::muzzle::uvAnimation(glow);
        if (native) logger().info("[muzzle-material] layer={} material={} src={} dst={} blend={} depthWrite={} uvAnim=({},{},{},{}) (native descriptor only; normal/deferred/RTX GPU acceptance pending)",
            glow ? "energy" : "background",native->mFullMaterialName.get(),
            static_cast<int>(native->blendStateDescription->blendSource),static_cast<int>(native->blendStateDescription->blendDestination),
            native->blendStateDescription->enableBlend,static_cast<int>(native->depthStencilStateDescription->depthWriteMask),
            uv[0],uv[1],uv[2],uv[3]);
    }
    auto* info=material->mRenderMaterialInfoPtr.get();
    return info && info->mPtr ? &*material : nullptr;
}

GunVisual* attachmentVisualFor(IClientInstance& client,pack::ResourceId const& id,bool trackFirstPerson=true) {
    auto [it,inserted]=attachmentCache.try_emplace(id);
    auto& asset=it->second;
    if (trackFirstPerson) ++(inserted ? counters.cacheMisses : counters.cacheHits);
    if (!inserted) return asset.failed ? nullptr : &asset;
    try {
        auto const& packs = TaczMod::getInstance().gunPacks();
        auto loaded=pack::loadAttachmentAssets(packs,id);
        asset.model=std::move(loaded.model);
        asset.laserBones = model::laser::attachmentLaserBones(asset.model);
        auto const* entry = packs.attachment(id);
        if (entry && entry->index.display) {
            if (auto const* display = packs.attachmentDisplay(*entry->index.display)) {
                asset.laserConfig = gun::laser::configOf(display->raw);
            }
        }
        asset.acog=id==pack::ResourceId{"tacz","scope_acog_ta31"}
            && asset.model.find("ocular")>=0 && asset.model.find("scope_body")>=0 && asset.model.find("scope_view")>=0;
        asset.rigid=model::compileRigidGunModel(asset.model);
        auto visibility=asset.acog ? model::scope::acogVisibility : model::attachmentVisibility;
        model::evaluateBoneFrame(asset.model,asset.rigid,{},visibility,asset.frame);
        asset.vertices=model::bake(asset.model,visibility);
        if (asset.vertices.empty()) {
            if (!asset.laserBones.empty()) return &asset;
            throw std::runtime_error("empty physical attachment mesh");
        }
        // Attachments use Java entityCutout, independently of gun display transparency.
        if (!uploadTexture(client,loaded.png,"attachment/"+loaded.textureId.ns+"/"+loaded.textureId.path,asset,loaded.textureId))
            throw std::runtime_error("attachment texture upload failed");
        return &asset;
    } catch (std::exception const& e) {
        logger().warn("[attachment-unavailable] id={} {}; no substitute model/texture (once per resource scope)",id.toString(),e.what());
        asset.failed=true;
        return nullptr;
    }
}

GunVisual* ammoVisualFor(IClientInstance& client, pack::GunPackRegistry const& packs, pack::ResourceId const& id) {
    auto [it, inserted] = ammoCache.try_emplace(id);
    auto& asset = it->second;
    if (!inserted) return asset.failed || asset.noModel ? nullptr : &asset;
    try {
        auto loaded = pack::loadAmmoModelAssets(packs, id);
        std::string png;
        std::string textureName;
        std::optional<pack::ResourceId> pbrSourceId;
        if (loaded) {
            asset.model = std::move(loaded->model);
            asset.thirdPersonScale = loaded->thirdPersonScale;
            asset.groundScale = loaded->groundScale;
            asset.fixedScale = loaded->fixedScale;
            png = std::move(loaded->png);
            textureName = "ammo/" + loaded->textureId.ns + "/" + loaded->textureId.path;
            pbrSourceId = std::move(loaded->textureId);
        } else {
            auto icon = pack::itemIcon(packs, {pack::ItemKind::Ammo, id});
            if (!icon) {
                asset.noModel = true;
                return nullptr;
            }
            auto bytes = packs.readFile(*icon, pack::ResourceLookup::Direct);
            if (!bytes || bytes->empty() || bytes->size() > static_cast<size_t>(std::numeric_limits<int>::max())) {
                throw std::runtime_error("ammo icon PNG missing or invalid");
            }
            int w = 0, h = 0;
            std::unique_ptr<stbi_uc, decltype(&stbi_image_free)> pixels(
                stbi_load_from_memory(reinterpret_cast<stbi_uc const*>(bytes->data()), static_cast<int>(bytes->size()),
                    &w, &h, nullptr, 4), stbi_image_free);
            if (!pixels) throw std::runtime_error("ammo icon PNG decode failed");
            asset.model = model::buildItemIconGeoModel({pixels.get(), static_cast<size_t>(w) * h * 4}, w, h);
            asset.thirdPersonScale = {0.55f, 0.55f, 0.55f};
            asset.groundScale = {0.5f, 0.5f, 0.5f};
            asset.fixedScale = {1.0f, 1.0f, 1.0f};
            png = std::move(*bytes);
            textureName = "ammo_2d/" + id.ns + "/" + id.path;
        }
        asset.rigid = model::compileRigidGunModel(asset.model);
        if (asset.rigid.groups.empty()) throw std::runtime_error("empty ammo mesh");
        model::evaluateBoneFrame(asset.model, asset.rigid, {},
            [](model::Bone const&, model::Bone const*) { return model::Visit::Draw; }, asset.frame);
        if (!uploadTexture(client, png, textureName, asset, std::move(pbrSourceId))) {
            throw std::runtime_error("ammo texture upload failed");
        }
        return &asset;
    } catch (std::exception const& e) {
        logger().warn("[ammo-unavailable] id={} {} (once per resource scope)", id.toString(), e.what());
        asset.failed = true;
        return nullptr;
    }
}

GunVisual* slotAdapterVisualFor(IClientInstance& client,pack::ResourceId const& id,bool trackFirstPerson=true) {
    auto [it,inserted]=adapterCache.try_emplace(id);
    auto& asset=it->second;
    if (trackFirstPerson) ++(inserted ? counters.cacheMisses : counters.cacheHits);
    if (!inserted) return asset.failed ? nullptr : &asset;
    try {
        auto loaded=pack::loadSlotAdapterAssets(TaczMod::getInstance().gunPacks(),id);
        asset.model=std::move(loaded.model);
        asset.mountOffset=loaded.mountOffset;
        asset.rigid=model::compileRigidGunModel(asset.model);
        model::evaluateBoneFrame(asset.model,asset.rigid,{},model::attachmentVisibility,asset.frame);
        asset.vertices=model::bake(asset.model,model::attachmentVisibility);
        if (asset.vertices.empty()) throw std::runtime_error("empty physical slot adapter mesh");
        if (!uploadTexture(client,loaded.png,"slot_adapter/"+loaded.textureId.ns+"/"+loaded.textureId.path,asset,loaded.textureId))
            throw std::runtime_error("slot adapter texture upload failed");
        return &asset;
    } catch (std::exception const& e) {
        logger().warn("[slot-adapter-unavailable] id={} {}; no substitute model/texture (once per resource scope)",id.toString(),e.what());
        asset.failed=true;
        return nullptr;
    }
}

struct ScopeFrame {
    bool merged=false;
    model::scope::Window ocular,window;
    glm::mat4 clipFromGun{1};
    glm::mat4 mount{1};
    model::scope::Stats stats;
    size_t uploads=0,groups=0,reused=0;
    std::array<double,6> ms{}; // bounds, clipping, upload, submit, Buffered end subset, group preparation
};
using ScopeClock=std::chrono::steady_clock;
double scopeElapsed(ScopeClock::time_point start) {
    return std::chrono::duration<double,std::milli>(ScopeClock::now()-start).count();
}
bool sameVertices(std::vector<model::Vertex> const& a,std::vector<model::Vertex> const& b) {
    if (a.size()!=b.size()) return false;
    for (size_t i=0;i<a.size();++i) if (a[i].pos!=b[i].pos || a[i].uv!=b[i].uv || a[i].normal!=b[i].normal) return false;
    return true;
}

void drawMuzzle(ItemInHandRenderer& renderer,BaseActorRenderContext& context,GunVisual& gun,anim::Snapshot const& pose,
    glm::mat4 const& base,glm::mat4 const& correction,ScopeFrame const* scope=nullptr) {
    auto& state=gun.muzzle;
    state.begin({pose.world,pose.shellEpoch,resourceSerial,pose.dimension});
    if (!anim::effectScopeCurrent(pose.world,pose.shellEpoch) || pose.puttingAway) { state.clear(); return; }
    auto request=anim::takeMuzzleRequest(pose.world,pose.shellEpoch);
    bool available=model::muzzle::available(gun.muzzleSettings,gun.muzzleBone);
    if (request) {
        state.trigger(*request,available && !model::muzzle::suppressedByAttachment(pose.muzzleFlashScale));
        if (!available && !gun.muzzleMissingLogged) {
            logger().info("[muzzle-unavailable] gun={} missing texture/locator or invalid scale; no substitute flash",pose.gun->toString());
            gun.muzzleMissingLogged=true;
        }
    }
    if (!state.expire(shellWallMillis()) || !available || model::muzzle::suppressedByAttachment(pose.muzzleFlashScale)) return;
    int bone=gun.muzzleBone;
    // Functional locator cubes are hidden by gunVisibility; only ancestors gate it.
    if (!gun.frame.parentVisible[bone]) return;
    auto& screen=context.mScreenContext;
    auto* asset=muzzleAssetFor(screen,context.mClientInstance,gun,*pose.gun);
    int lighting=resourceKey ? resourceKey->lighting : -1;
    bool rtxCutout=model::muzzle::usesRtxCutout(lighting);
    auto* background=rtxCutout ? gunMaterial(model::muzzle::RtxCutoutMaterialIndex,renderer,context.mClientInstance) : muzzleMaterial(false);
    auto* energy=rtxCutout ? background : muzzleMaterial(true);
    auto native=[](mce::MaterialPtr const* material) {
        auto* info=material ? material->mRenderMaterialInfoPtr.get() : nullptr;
        return info ? info->mPtr.get() : nullptr;
    };
    auto group=rtxCutout ? "MovingBlockActorRenderer::mBlockMaterials" : model::muzzle::MaterialGroupName;
    auto* light=context.mClientInstance.getLightTexture();
    if (muzzleResolutionDiagnostic.take(pose.world)) {
        for (int layer=0;layer<2;++layer) {
            auto* material=layer ? energy : background;
            auto* info=rtxCutout ? (material ? material->mRenderMaterialInfoPtr.get() : nullptr)
                : muzzleMaterials[layer]->mRenderMaterialInfoPtr.get();
            auto resolution=model::muzzle::materialResolution(info!=nullptr,info && info->mPtr);
            logger().info("[muzzle-resolution] world={} serial={} backend={} component={} group={} name={} status={}",
                pose.world,resourceSerial,lighting,
                layer ? "energy" : "background",group,rtxCutout ? "RenderlayerAlphatest" : model::muzzle::materialName(layer==1),
                model::muzzle::resolutionName(resolution));
        }
        logger().info("[muzzle-resolution] world={} serial={} backend={} component=light source=IClientInstance::getLightTexture status={}",
            pose.world,resourceSerial,resourceKey ? resourceKey->lighting : -1,light ? "resolved" : "missing");
    }
    if (!asset || !native(background) || !native(energy) || !light) {
        if (rtxCutout) {
            if (!gun.muzzleBackendWarning)
                logger().error("[muzzle-rtx-open] world={} materialIndex={} group={} name=RenderlayerAlphatest asset={} backgroundNative={} energyNative={} light={}; no RTX flash drawn, no fallback",
                    pose.world,model::muzzle::RtxCutoutMaterialIndex,group,
                    asset!=nullptr,native(background)!=nullptr,native(energy)!=nullptr,light!=nullptr);
        } else if (asset && !gun.muzzleBackendWarning) logger().error("[muzzle-backend-open] gun={} backend={} background={} energy={} light={} group={} names={}/{}; no cutout/opaque fallback",
            pose.gun->toString(),lighting,background!=nullptr,energy!=nullptr,light!=nullptr,
            model::muzzle::MaterialGroupName,model::muzzle::BackgroundMaterial,model::muzzle::EnergyMaterial);
        gun.muzzleBackendWarning=true; return;
    }
    auto now=shellWallMillis();
    if (!state.expire(now)) return; // first asset upload does not extend/restart 50 ms
    bool captured=state.capture(gun.modelView*gun.frame.world[bone]);
    auto const& shot=*state.shot;
    auto const& settings=*gun.muzzleSettings;
    if (captured && shot.diagnostic) {
        auto origin=glm::vec3((*state.captured)[3]);
        logger().info("[muzzle-capture] gun={} serial={} triggerMs={} captureMs={} locator=muzzle_flash viewOrigin=({:.6f},{:.6f},{:.6f}) configuredScale={} renderScale={} texture={}",
            pose.gun->toString(),shot.serial,shot.at,now,origin.x,origin.y,origin.z,settings.scale,
            model::muzzle::scale(settings.scale,now-shot.at),settings.texture->toString());
    }
    // SlotModel(true) supplies maximum sky AND block light in both Java layers.
    // These are draw constants, not a light actor or an environmental light source.
    BrightnessPair full; full.sky->mValue=15; full.block->mValue=15;
    auto* player=context.mClientInstance.getLocalPlayer();
    if (!player) return;
    auto const view=screen.camera.viewMatrixStack->top()._m.get();
    auto const projection=screen.camera.projectionMatrixStack->top()._m.get();
    for (int layer=0;layer<2;++layer) {
        glm::mat4 const worldM=base*correction*(*state.captured)
            *model::muzzle::layerTransform(settings.scale*pose.muzzleFlashScale,now-shot.at,shot.rotation,layer==1);
        mce::Mesh const* drawMesh=&*asset->mesh;
        uint drawCount=asset->vertexCount;
        if (scope && !scope->window.empty()) {
            glm::mat4 const clipFromLocal=projection*view*worldM;
            if (!model::scope::disjoint(asset->vertices,clipFromLocal,scope->window)) {
                auto cut=model::scope::subtract(asset->vertices,clipFromLocal,scope->window);
                std::vector<model::Vertex> clipped;
                clipped.reserve(cut.untouched.size()+cut.clipped.size());
                clipped.insert(clipped.end(),cut.untouched.begin(),cut.untouched.end());
                clipped.insert(clipped.end(),cut.clipped.begin(),cut.clipped.end());
                if (clipped.empty()) continue;
                if (asset->windowMeshes.size()<2) asset->windowMeshes.resize(2);
                if (!asset->windowMeshes[layer]) asset->windowMeshes[layer]=std::make_unique<GunVisual::WindowMesh>();
                auto& entry=*asset->windowMeshes[layer];
                if (!sameVertices(entry.changingVertices,clipped) || !entry.changing.mesh) {
                    entry.changingVertices=std::move(clipped);
                    entry.changing.mesh.reset();
                    entry.changing.count=0;
                    entry.changing.mesh.emplace(uploadMesh(screen,entry.changingVertices,false,entry.changing.count,nullptr,nullptr,false));
                }
                if (!entry.changing.mesh || !entry.changing.mesh->isValid() || !entry.changing.count) continue;
                drawMesh=&*entry.changing.mesh;
                drawCount=entry.changing.count;
            }
        }
        // Normal/deferred retain energySwirl's fixed whole-tile offset. RTX uses
        // the same unshifted block-cutout constants as the live-tested cutout route.
        auto uv=model::muzzle::drawUvAnimation(lighting,layer==1);
        ActorShaderManager::setupShaderParameters(screen,player->getDimensionBlockSource(),full,
            glm::vec4{1,1,1,1},1.f,true,*light,Vec2{1,1},Vec4{uv[0],uv[1],uv[2],uv[3]});
        auto matrix=screen.camera.worldMatrixStack->push(false);
        matrix.stack->_isDirty=true;
        matrix.mat->_m=worldM;
        try {
            if (muzzleLayerDiagnostic.draws(layer==1)) {
                auto* material=layer==1 ? energy : background;
                auto const& texture=rtxCutout ? asset->cutoutTexture
                    : (layer==1 && !std::holds_alternative<std::monostate>(asset->energyTexture)) ? asset->energyTexture
                    : asset->texture;
                drawMesh->renderMesh(screen,*material,texture,0,drawCount,OffscreenCaptureDescription{},nullptr);
                if (rtxCutout && muzzleRtxDrawDiagnostic.take(pose.world))
                    logger().info("[muzzle-rtx-draw] world={} serial={} firstLayer={} materialIndex={} material={} texture=java-cutout-.1 uvAnim=({},{},{},{}) (shared by both layers; hard edges, no additive glow)",
                        pose.world,resourceSerial,layer ? "energy" : "background",
                        model::muzzle::RtxCutoutMaterialIndex,native(material)->mFullMaterialName.get(),
                        uv[0],uv[1],uv[2],uv[3]);
            }
        }
        catch (...) { pop(matrix); throw; }
        pop(matrix);
    }
}
size_t drawWindowGroup(ScreenContext& screen,GunVisual& asset,size_t index,glm::mat4 const& clip,
    model::scope::Window const& window,bool twoSided,mce::MaterialPtr const& material,TextureVariant const& texture,ScopeFrame& frame) {
    auto const& group=asset.rigid.groups[index];
    if (!model::drawableRigidBone(asset.frame,group.bone)) return 0;
    ++frame.groups;
    auto prepareStart=ScopeClock::now();
    // Repeat UVs are split before clipping, while they still have parser rectangular topology.
    if (asset.windowSource.size()!=asset.rigid.groups.size()) {
        asset.windowSource.clear(); asset.windowSource.reserve(asset.rigid.groups.size());
        for (auto const& g:asset.rigid.groups) asset.windowSource.push_back(model::packedRepeatUVQuads(g.vertices));
    }
    auto localClip=clip*asset.frame.world[group.bone];
    frame.ms[5]+=scopeElapsed(prepareStart);
    model::scope::Cut cut;
    auto boundsStart=ScopeClock::now();
    bool distant=model::scope::disjoint(asset.windowSource[index],localClip,window);
    frame.ms[0]+=scopeElapsed(boundsStart);
    if (distant) {
        cut.untouched=asset.windowSource[index];
        cut.stats.triangles=cut.stats.output=cut.untouched.size()/2;
    } else {
        auto clipStart=ScopeClock::now();
        cut=model::scope::subtract(asset.windowSource[index],localClip,window);
        frame.ms[1]+=scopeElapsed(clipStart);
    }
    frame.stats.triangles+=cut.stats.triangles; frame.stats.intersecting+=cut.stats.intersecting;
    frame.stats.output+=cut.stats.output;
    if (asset.windowMeshes.size()!=asset.rigid.groups.size()) asset.windowMeshes.resize(asset.rigid.groups.size());
    auto& entry=asset.windowMeshes[index];
    if (!entry) entry=std::make_unique<GunVisual::WindowMesh>();
    auto update=[&](GunVisual::GroupMesh& mesh,std::vector<model::Vertex>& old,std::vector<model::Vertex> const& vertices) {
        if (entry->twoSided==twoSided && sameVertices(old,vertices) && (vertices.empty() || mesh.mesh)) { ++frame.reused; return; }
        old=vertices; mesh.mesh.reset(); mesh.count=0;
        if (vertices.empty()) return;
        mesh.origin=model::localMeshOrigin(vertices);
        auto local=vertices; for (auto& v:local) v.pos-=mesh.origin;
        auto uploadStart=ScopeClock::now();
        mesh.mesh.emplace(uploadMesh(screen,local,twoSided,mesh.count,nullptr,&frame.ms[4])); ++frame.uploads;
        frame.ms[2]+=scopeElapsed(uploadStart);
    };
    update(entry->outside,entry->outsideVertices,cut.untouched);
    update(entry->changing,entry->changingVertices,cut.clipped);
    entry->twoSided=twoSided;
    size_t calls=0;
    for (auto const* mesh:{&entry->outside,&entry->changing}) {
        if (!mesh->count) continue;
        if (!mesh->mesh || !mesh->mesh->isValid()) throw std::runtime_error("scope CPU window mesh invalid");
        auto matrix=screen.camera.worldMatrixStack->push(false); matrix.stack->_isDirty=true;
        matrix.mat->_m=matrix.mat->_m.get()*model::localMeshMatrix(asset.frame.world[group.bone],mesh->origin);
        try {
            auto submitStart=ScopeClock::now();
            mesh->mesh->renderMesh(screen,material,texture,0,mesh->count,OffscreenCaptureDescription{},nullptr);
            frame.ms[3]+=scopeElapsed(submitStart); ++calls; ++counters.draws;
        }
        catch (...) { pop(matrix); throw; }
        pop(matrix);
    }
    return calls;
}
struct WindowDraw { model::scope::Range range; bool immutable=false; };
void appendWindowGroup(GunVisual& asset,size_t index,glm::mat4 const& clip,
    model::scope::Window const& window,ScopeFrame& frame,model::scope::Batch& batch,std::vector<WindowDraw>& draws) {
    auto const& group=asset.rigid.groups[index];
    if (!model::drawableRigidBone(asset.frame,group.bone)) return;
    ++frame.groups;
    auto prepareStart=ScopeClock::now();
    if (asset.windowSource.size()!=asset.rigid.groups.size()) {
        asset.windowSource.clear(); asset.windowSource.reserve(asset.rigid.groups.size());
        for (auto const& g:asset.rigid.groups) asset.windowSource.push_back(model::packedRepeatUVQuads(g.vertices));
    }
    if (!asset.windowBatch) asset.windowBatch=std::make_unique<GunVisual::WindowBatch>();
    auto& entry=*asset.windowBatch;
    if (entry.staticRanges.empty()) {
        for (size_t i=0;i<asset.windowSource.size();++i) {
            auto const& source=asset.windowSource[i];
            model::scope::Range range{i,entry.staticBatch.vertices.size(),source.size(),model::localMeshOrigin(source)};
            entry.staticRanges.push_back(range);
            entry.staticBatch.append(i,source,range.origin);
        }
    }
    auto localClip=clip*asset.frame.world[group.bone];
    frame.ms[5]+=scopeElapsed(prepareStart);
    model::scope::Cut cut;
    auto boundsStart=ScopeClock::now();
    bool distant=model::scope::disjoint(asset.windowSource[index],localClip,window);
    frame.ms[0]+=scopeElapsed(boundsStart);
    if (distant) {
        auto triangles=asset.windowSource[index].size()/2;
        frame.stats.triangles+=triangles; frame.stats.output+=triangles;
        if (entry.staticRanges[index].count) draws.push_back({entry.staticRanges[index],true});
        ++frame.reused;
        return;
    } else {
        auto clipStart=ScopeClock::now();
        cut=model::scope::subtract(asset.windowSource[index],localClip,window);
        frame.ms[1]+=scopeElapsed(clipStart);
    }
    frame.stats.triangles+=cut.stats.triangles; frame.stats.intersecting+=cut.stats.intersecting;
    frame.stats.output+=cut.stats.output;
    // Preserve precisely the old per-piece local frame. Animated bone matrices
    // remain draw constants, never baked into half-precision vertex positions.
    prepareStart=ScopeClock::now();
    for (auto const* piece:{&cut.untouched,&cut.clipped}) {
        if (piece->empty()) continue;
        auto first=batch.vertices.size(); auto origin=model::localMeshOrigin(*piece);
        batch.append(index,*piece,origin);
        // Combine the old outside/changing calls only when their local frames match.
        if (!draws.empty() && !draws.back().immutable && draws.back().range.group==index
            && draws.back().range.origin==origin && draws.back().range.first+draws.back().range.count==first)
            draws.back().range.count+=piece->size();
        else draws.push_back({{index,first,piece->size(),origin},false});
    }
    frame.ms[5]+=scopeElapsed(prepareStart);
}
size_t drawWindowBatch(ScreenContext& screen,GunVisual& asset,model::scope::Batch batch,std::vector<WindowDraw> const& draws,bool twoSided,
    mce::MaterialPtr const& material,TextureVariant const& texture,ScopeFrame& frame) {
    if (!asset.windowBatch) asset.windowBatch=std::make_unique<GunVisual::WindowBatch>();
    auto& entry=*asset.windowBatch;
    if (!entry.staticReady || entry.twoSided!=twoSided) {
        entry.staticGpu.mesh.reset(); entry.staticGpu.count=0;
        if (!entry.staticBatch.vertices.empty()) {
            auto start=ScopeClock::now();
            entry.staticGpu.mesh.emplace(uploadMesh(screen,entry.staticBatch.vertices,twoSided,entry.staticGpu.count,nullptr,&frame.ms[4]));
            frame.ms[2]+=scopeElapsed(start); ++frame.uploads;
        }
        entry.staticReady=true;
    }
    if (entry.twoSided==twoSided && model::scope::reusable(entry.previous,batch)
        && (batch.vertices.empty() || entry.gpu.mesh)) ++frame.reused;
    else {
        entry.gpu.mesh.reset(); entry.gpu.count=0;
        if (!batch.vertices.empty()) {
            auto start=ScopeClock::now();
            entry.gpu.mesh.emplace(uploadMesh(screen,batch.vertices,twoSided,entry.gpu.count,nullptr,&frame.ms[4]));
            frame.ms[2]+=scopeElapsed(start); ++frame.uploads;
        }
        entry.previous=std::move(batch); entry.twoSided=twoSided;
    }
    size_t calls=0;
    uint sides=twoSided ? 2 : 1;
    for (auto const& draw:draws) {
        auto const& range=draw.range;
        auto const& gpu=draw.immutable ? entry.staticGpu : entry.gpu;
        if (!gpu.mesh || !gpu.mesh->isValid()) throw std::runtime_error("scope CPU window batch invalid");
        if (range.first && !entry.loggedRange) {
            auto const& data=gpu.mesh->mMeshData.get();
            auto nativeCount=gpu.mesh->mVertexCount.get();
            logger().warn("[scope-range] EXPERIMENTAL firstVertex={} vertexCount={} sides={} passedStart={} passedCount={} nativeMode={} nativeVertexCount={} CPUpositions={} CPUindices={} (CPU metadata only; does not prove GPU range units; /taczscope perf 0 restores safe submissions)",
                range.first,range.count,sides,range.first*sides,range.count*sides,
                static_cast<int>(gpu.mesh->mPrimitiveMode),nativeCount.value_or(0),data.mPositions->size(),data.mIndices->size());
            entry.loggedRange=true;
        }
        auto const& group=asset.rigid.groups[range.group];
        auto matrix=screen.camera.worldMatrixStack->push(false); matrix.stack->_isDirty=true;
        matrix.mat->_m=matrix.mat->_m.get()*model::localMeshMatrix(asset.frame.world[group.bone],range.origin);
        try {
            auto start=ScopeClock::now();
            // Deliberately retained only for opt-in diagnosis of the failed
            // 0.4.87 experiment. These are vertex offsets, not verified engine
            // index offsets. Do not infer a 6/4 fix from the QuadList enum.
            gpu.mesh->renderMesh(screen,material,texture,static_cast<uint>(range.first)*sides,
                static_cast<uint>(range.count)*sides,OffscreenCaptureDescription{},nullptr);
            frame.ms[3]+=scopeElapsed(start); ++calls; ++counters.draws;
        } catch (...) { pop(matrix); throw; }
        pop(matrix);
    }
    return calls;
}
ScopeFrame scopeFrame(ScreenContext& screen,GunVisual const& gun,GunVisual const& asset,glm::mat4 const& selectedBase,
    float progress,std::optional<std::array<float, 3>> const& mountOffset) {
    ScopeFrame out;
    out.merged=scopePerformance.mergedRanges();
    auto viewBase=screen.camera.viewMatrixStack->top()._m.get()*selectedBase;
    auto projection=screen.camera.projectionMatrixStack->top()._m.get();
    out.clipFromGun=projection*viewBase*gun.transform;
    int locator=gun.model.find("scope_pos");
    out.mount=model::attachmentPlacement(gun.frame.world[locator],mountOffset);
    auto clip=out.clipFromGun*out.mount;
    for (auto const& group:asset.rigid.groups) if (model::scope::part(asset.model,group.bone)==model::scope::Part::Ocular) {
        auto contour=model::scope::projectQuads(group.vertices,clip*asset.frame.world[group.bone]);
        out.ocular.insert(out.ocular.end(),contour.begin(),contour.end());
    }
    auto origin=viewBase*gun.modelView*out.mount*asset.frame.world[asset.model.find("ocular")]*glm::vec4(0,0,0,1);
    // Transport per-draw projection correction into view space; eye-box vertices
    // themselves are already in view space, exactly as Java's z=-90 fan.
    if (std::abs(glm::determinant(viewBase))>1e-10f && std::abs(glm::determinant(gun.modelView))>1e-10f) {
        auto correction=gun.transform*glm::inverse(gun.modelView); // includes frozen model's captured correction
        auto viewProjection=projection*viewBase*correction*glm::inverse(viewBase);
        out.window=model::scope::intersect(out.ocular,model::scope::eyeBox(glm::vec3(origin),viewProjection,progress));
    }
    return out;
}
size_t drawScope(ItemInHandRenderer& renderer,BaseActorRenderContext& context,GunVisual& asset,
    ScopeFrame& frame,bool twoSided,int materialIndex,bool alphaCompatibility) {
    int cutout=materialIndex==7 ? 6 : materialIndex;
    auto* material=gunMaterial(cutout,renderer,context.mClientInstance);
    if (!material) return 0;
    auto& screen=context.mScreenContext;
    auto const& texture=(cutout==4 || cutout==5) ? TextureVariant{} : alphaCompatibility ? asset.cutoutTexture : asset.texture;
    auto matrix=screen.camera.worldMatrixStack->push(false); matrix.stack->_isDirty=true;
    matrix.mat->_m=matrix.mat->_m.get()*frame.mount;
    auto clip=frame.clipFromGun*frame.mount;
    size_t calls=0;
    model::scope::Window const empty;
    model::scope::Batch batch;
    std::vector<WindowDraw> draws;
    try {
        // Ring is physical geometry and is never included in the subtraction mask.
        for (auto phase:{model::scope::Part::Ring,model::scope::Part::Body,model::scope::Part::Ocular,model::scope::Part::Physical})
            for (size_t i=0;i<asset.rigid.groups.size();++i) if (model::scope::part(asset.model,asset.rigid.groups[i].bone)==phase) {
                auto const& mask=phase==model::scope::Part::Body ? frame.ocular
                    : phase==model::scope::Part::Ocular ? frame.window : empty;
                if (frame.merged) appendWindowGroup(asset,i,clip,mask,frame,batch,draws);
                else calls+=drawWindowGroup(screen,asset,i,clip,mask,twoSided,*material,texture,frame);
            }
        if (frame.merged) calls+=drawWindowBatch(screen,asset,std::move(batch),draws,twoSided,*material,texture,frame);
    } catch (...) { pop(matrix); throw; }
    pop(matrix); return calls;
}

size_t drawAttachments(ItemInHandRenderer& renderer,BaseActorRenderContext& context,GunVisual& gun,
    anim::Snapshot const& pose,int path,bool twoSided,int materialIndex,bool alphaCompatibility,bool scopeDrawn=false) {
    auto& screen=context.mScreenContext;
    size_t calls=0;
    // Same held material resolver and actor-local lighting as the gun on all backends.
    // Java AttachmentRender always requests cutout, including on a translucent gun.
    auto cutout=materialIndex==7 ? 6 : materialIndex;
    auto* material=gunMaterial(cutout,renderer,context.mClientInstance);
    if (!material) return 0;
    auto drawMesh=[&](GunVisual& asset,pack::ResourceId const& id,glm::mat4 const& placement) {
        try {
            if (path==0) {
                if (!asset.mesh || asset.meshTwoSided!=twoSided) buildMesh(screen,asset,twoSided);
                if (!asset.mesh->isValid()) throw std::runtime_error("invalid attachment GPU mesh");
            } else {
                ensureRigidMeshes(screen,asset,twoSided);
                for (auto const& group:asset.rigidMeshes[twoSided ? 1 : 0])
                    if (!group->mesh || !group->mesh->isValid()) throw std::runtime_error("invalid attachment GPU group");
            }
        } catch (std::exception const& e) {
            asset.failed=true;
            logger().warn("[attachment-unavailable] id={} {}; no substitute mesh (once per resource scope)",id.toString(),e.what());
            return;
        }
        auto const& texture=(cutout==4 || cutout==5) ? TextureVariant{}
            : alphaCompatibility ? asset.cutoutTexture : asset.texture;
        auto matrix=screen.camera.worldMatrixStack->push(false);
        matrix.stack->_isDirty=true;
        matrix.mat->_m=matrix.mat->_m.get()*placement;
        try {
            if (path==0) {
                asset.mesh->renderMesh(screen,*material,texture,0,asset.vertexCount,OffscreenCaptureDescription{},nullptr);
                ++calls; ++counters.draws;
            } else {
                auto const& meshes=asset.rigidMeshes[twoSided ? 1 : 0];
                for (size_t i=0;i<asset.rigid.groups.size();++i) {
                    auto const& group=asset.rigid.groups[i];
                    if (!model::drawableRigidBone(asset.frame,group.bone) || !meshes[i]->mesh->isValid()) continue;
                    auto local=screen.camera.worldMatrixStack->push(false);
                    local.stack->_isDirty=true;
                    local.mat->_m=local.mat->_m.get()*model::localMeshMatrix(asset.frame.world[group.bone],meshes[i]->origin);
                    try {
                        meshes[i]->mesh->renderMesh(screen,*material,texture,0,meshes[i]->count,OffscreenCaptureDescription{},nullptr);
                        ++calls; ++counters.draws;
                    } catch (...) { pop(local); throw; }
                    pop(local);
                }
            }
        } catch (...) { pop(matrix); throw; }
        pop(matrix);
    };
    for (size_t slot=0;slot<pose.attachments.size();++slot) {
        if (!pose.attachments[slot]) continue;
        auto locator=std::string(gun::AttachmentTypes[slot].serialized)+"_pos";
        int bone=gun.model.find(locator);
        if (bone<0) {
            if (!gun.attachmentLocatorWarnings[slot]) logger().warn("[attachment-unavailable] gun={} locator={} missing; no guessed placement",pose.gun->toString(),locator);
            gun.attachmentLocatorWarnings[slot]=true;
            continue;
        }
        if (!gun.frame.parentVisible[bone]) continue;
        auto const& locatorWorld=gun.frame.world[bone];
        auto* adapter=pose.slotAdapters[slot] ? slotAdapterVisualFor(context.mClientInstance,*pose.slotAdapters[slot]) : nullptr;
        if (adapter) drawMesh(*adapter,*pose.slotAdapters[slot],model::attachmentPlacement(locatorWorld));
        if (slot==0 && scopeDrawn) continue;
        auto* asset=attachmentVisualFor(context.mClientInstance,*pose.attachments[slot]);
        if (asset && !asset->vertices.empty()) drawMesh(*asset,*pose.attachments[slot],
            model::attachmentPlacement(locatorWorld,adapter ? adapter->mountOffset : std::nullopt));
    }
    return calls;
}

mce::MaterialPtr const* laserAdditiveMaterial(int lighting) {
    auto& material = laserResources.additiveMaterial;
    bool firstLookup = !material;
    if (firstLookup) {
        material.emplace(mce::RenderMaterialGroup::switchable(), HashedString{model::laser::AdditiveMaterial});
    }
    auto* info = material->mRenderMaterialInfoPtr.get();
    auto* native = info ? info->mPtr.get() : nullptr;
    if (firstLookup) {
        if (native) {
            logger().info("[laser-material] material={} src={} dst={} blend={} depthWrite={} backend={}",
                native->mFullMaterialName.get(), static_cast<int>(native->blendStateDescription->blendSource),
                static_cast<int>(native->blendStateDescription->blendDestination), native->blendStateDescription->enableBlend,
                static_cast<int>(native->depthStencilStateDescription->depthWriteMask), lighting);
        } else {
            logger().warn("[laser-material] material={} group={} backend={} unresolved",
                model::laser::AdditiveMaterial, model::laser::AdditiveMaterialGroupName, lighting);
        }
    }
    return native ? &*material : nullptr;
}

void uploadLaserTexture(IClientInstance& client) {
    auto png = TaczMod::getInstance().gunPacks().readFile(
        "assets/tacz/textures/entity/beam.png", pack::ResourceLookup::Direct);
    if (!png || png->size() > std::numeric_limits<int>::max()) throw std::runtime_error("missing or oversized beam PNG");
    int width = 0, height = 0, channels = 0;
    std::unique_ptr<stbi_uc, decltype(&stbi_image_free)> pixels(
        stbi_load_from_memory(reinterpret_cast<stbi_uc const*>(png->data()), static_cast<int>(png->size()),
            &width, &height, &channels, 4), stbi_image_free);
    if (!pixels) throw std::runtime_error("invalid beam PNG");
    mce::Image image(static_cast<uint32_t>(width), static_cast<uint32_t>(height), mce::ImageFormat::RGBA8Unorm, mce::ImageUsage::SRGB);
    image.mAlphaUsage = mce::AlphaUsage::Transparent;
    image.setRawImage(mce::Blob(pixels.get(), static_cast<size_t>(width) * height * 4));

    auto group = client.getTextureGroup();
    if (!group) throw std::runtime_error("beam texture group unavailable");
    auto name = fmt::format("tacz/runtime/{}/{}/laser-beam", resourceKey->world, resourceSerial);
    auto location = std::make_unique<ResourceLocation>(Core::PathView(name), ResourceFileSystem::Raw);
    auto& texture = uploadGunImage(*group, *location, std::move(image));
    laserResources.owner = group;
    laserResources.location = std::move(location);
    laserResources.texture = mce::TexturePtr(texture, *laserResources.location, cg::TextureSetLayerType::Color);
}

mce::Mesh const& laserMesh(ScreenContext& screen, int color, bool fadeOut) {
    auto key = std::pair{static_cast<uint32_t>(gun::laser::rgb(color)), fadeOut};
    auto& meshes = laserResources.meshes;
    auto cached = std::find_if(meshes.begin(), meshes.end(), [&](auto const& entry) { return entry.key == key; });
    if (cached != meshes.end()) {
        meshes.splice(meshes.begin(), meshes, cached);
        return meshes.front().mesh;
    }

    auto vertices = model::laser::unitBeamVertices(fadeOut);
    auto rgb = model::laser::normalizedRgb(color);
    Tessellator batch(screen.tessellator.mBufferResourceService);
    batch.begin({}, mce::PrimitiveMode::QuadList, static_cast<int>(vertices.size()), false);
    for (auto const& v : vertices) {
        batch.color(rgb.r, rgb.g, rgb.b, v.alpha);
        batch.mNextUV[0] = v.uv;
        batch.mNextUV[1] = model::ammo::lightUV(15);
        batch.mNextNormal = glm::vec4(v.normal, 0);
        batch.mNextPBRTextureIdx = 65535;
        batch.vertex(v.pos.x, v.pos.y, v.pos.z);
    }
    constexpr auto fields = static_cast<SupplementaryFieldAutoGenerationMode>(3);
    auto mesh = batch.end(Tessellator::UploadMode::Buffered, "tacz laser beam", fields);
    if (!mesh.isValid() || mesh.mMeshData->mTangents->size() != vertices.size()) {
        throw std::runtime_error("invalid beam mesh or tangents");
    }
    meshes.emplace_front(key, std::move(mesh));
    constexpr size_t MeshLimit = 24;
    if (meshes.size() > MeshLimit) meshes.pop_back();
    return meshes.front().mesh;
}

struct LaserPreview {
    std::optional<int> gun;
    std::array<std::optional<int>, gun::RenderAttachmentSlots> attachments{};
};

struct LaserDraw {
    ItemInHandRenderer& renderer;
    BaseActorRenderContext& context;
    Actor& actor;
    mce::MaterialPtr const* material = nullptr;
    bool additive = false;
    size_t submitted = 0;

    void emit(glm::mat4 const& anchor, model::laser::BeamDimensions dimensions, int color) {
        auto& client = context.mClientInstance;
        auto& screen = context.mScreenContext;
        if (!material) {
            auto* light = client.getLightTexture();
            if (!light) return;
            int lighting = resourceKey->lighting;
            if (model::laser::usesAdditiveMaterial(lighting)) material = laserAdditiveMaterial(lighting);
            additive = material != nullptr;
            if (!additive) {
                material = gunMaterial(7, renderer, client);
                if (!material) return;
            }
            if (!laserResources.location) uploadLaserTexture(client);
            BrightnessPair full;
            full.sky->mValue = 15;
            full.block->mValue = 15;
            ActorShaderManager::setupShaderParameters(screen, actor.getDimensionBlockSource(), full, glm::vec4(1),
                1.f, additive, *light, Vec2{1, 1}, Vec4{0, 0, 0, 0});
        }
        auto const& mesh = laserMesh(screen, color, true);
        auto vertexCount = static_cast<uint>(mesh.mMeshData->mPositions->size());
        auto matrix = screen.camera.worldMatrixStack->push(false);
        matrix.stack->_isDirty = true;
        matrix.mat->_m = matrix.mat->_m.get() * glm::scale(anchor, glm::vec3(dimensions.width, dimensions.width, dimensions.length));
        try {
            if (additive) {
                mesh.renderMesh(screen, *material, laserResources.texture, 0, vertexCount, OffscreenCaptureDescription{}, nullptr);
            } else {
                model::hole::SingleBlockScope flags(screen.isDrawingMovingBlock, screen.isAlphaMaskedTintEnabled);
                mesh.renderMesh(screen, *material, laserResources.texture, 0, vertexCount, OffscreenCaptureDescription{}, nullptr);
            }
        } catch (...) { pop(matrix); throw; }
        pop(matrix);
        ++submitted;
    }
};

void drawLaserBeams(ItemInHandRenderer& renderer, BaseActorRenderContext& context, LocalPlayer& player,
    GunVisual const& visual, anim::Snapshot const& pose, LaserPreview const& preview) {
    if (laserResources.failed) return;
    auto& client = context.mClientInstance;
    LaserDraw draw{renderer, context, player};
    try {
        int bone = visual.laserBone;
        if (bone >= 0 && visual.frame.parentVisible[bone]) {
            if (auto dimensions = model::laser::firstPersonDimensions(visual.laserConfig)) {
                int color = model::laser::resolveColor(preview.gun, gun::laser::resolve(pose.gunLaserColor, visual.laserConfig));
                draw.emit(visual.frame.world[bone], *dimensions, color);
            }
        }
        for (size_t slot = 0; slot < pose.attachments.size(); ++slot) {
            if (!pose.attachments[slot]) continue;
            int locator = visual.model.find(std::string(gun::AttachmentTypes[slot].serialized) + "_pos");
            if (locator < 0 || !visual.frame.parentVisible[locator]) continue;
            auto* asset = attachmentVisualFor(client, *pose.attachments[slot]);
            if (!asset || asset->laserBones.empty()) continue;
            auto dimensions = model::laser::firstPersonDimensions(asset->laserConfig);
            if (!dimensions) continue;
            int color = model::laser::resolveColor(preview.attachments[slot],
                gun::laser::resolve(pose.attachmentLaserColors[slot], asset->laserConfig));
            auto* adapter = pose.slotAdapters[slot] ? slotAdapterVisualFor(client, *pose.slotAdapters[slot]) : nullptr;
            auto placement = model::attachmentPlacement(visual.frame.world[locator], adapter ? adapter->mountOffset : std::nullopt);
            for (int beamBone : asset->laserBones) {
                if (asset->frame.parentVisible[beamBone]) draw.emit(placement * asset->frame.world[beamBone], *dimensions, color);
            }
        }
    } catch (std::exception const& e) {
        laserResources.failed = true;
        logger().warn("[laser-beam] world={} resource={} render failed: {}", pose.world, resourceSerial, e.what());
    }
    if (draw.submitted && !laserResources.loggedSubmission) {
        laserResources.loggedSubmission = true;
        logger().info("[laser-beam] submitted {} beam(s) gun={} world={} backend={} path={}",
            draw.submitted, pose.gun->toString(), pose.world, resourceKey->lighting,
            draw.additive ? model::laser::AdditiveMaterial : "held-blend");
    }
}

struct MuzzleSmoke {
    std::optional<pack::SmokeDirectionConfig> direction;
    float size;
    float speed;
    float count;
    float forwardOffsetBb;
};

std::optional<MuzzleSmoke> resolveMuzzleSmoke(pack::GunPackRegistry const& packs, pack::GunData const& gunData,
    gun::InstalledAttachments const& installed, pack::MuzzleFlash const& settings) {
    constexpr size_t muzzleSlot = 1;
    std::string_view muzzleId = installed[muzzleSlot];
    auto const* muzzle = pack::attachmentEffectData(packs, gunData, installed, muzzleSlot);
    if (muzzleId.empty()) {
        auto const* builtin = gun::effectField(gunData.builtinAttachments, gun::AttachmentTypes[muzzleSlot].serialized);
        // Java uses the display attachment for an empty slot. String shorthand names that same attachment.
        auto const* display = builtin && builtin->is_object() ? gun::effectField(*builtin, "display_attachment") : builtin;
        if (display && display->is_string()) {
            gun::InstalledAttachments builtinMuzzle{};
            muzzleId = display->get_ref<std::string const&>();
            builtinMuzzle[muzzleSlot] = muzzleId;
            muzzle = pack::attachmentEffectData(packs, gunData, builtinMuzzle, muzzleSlot);
        }
    }

    auto multiplier = [&](std::string_view key) {
        auto value = static_cast<float>(muzzle ? gun::effectNumber(gun::effectField(*muzzle, key), 1.) : 1.);
        return std::isfinite(value) ? value : 1.f;
    };
    auto hider = multiplier("smoke_hider");
    if (hider <= 0.f) return std::nullopt;
    auto direction = muzzle ? pack::parseSmokeDirectionConfig(*muzzle) : std::nullopt;
    auto speedScale = multiplier("smoke_speed_scale");
    auto countScale = multiplier("smoke_count_scale");
    auto attachmentId = muzzle ? pack::ResourceId::parse(muzzleId) : std::nullopt;
    auto const* attachment = attachmentId ? packs.attachment(*attachmentId) : nullptr;
    auto const* display = attachment && attachment->index.display ? packs.attachmentDisplay(*attachment->index.display) : nullptr;
    auto displayOffset = display && std::isfinite(display->muzzleFlashOffset) ? display->muzzleFlashOffset : 0.f;
    auto offsetBb = gun::effectNumber(muzzle ? gun::effectField(*muzzle, "muzzle_flash_offset") : nullptr, displayOffset);
    auto forwardOffsetBb = std::abs(offsetBb) <= std::numeric_limits<float>::max() ? static_cast<float>(offsetBb) : displayOffset;
    auto scaleOrDefault = [](float value, float defaultValue, float multiplier) {
        return multiplier == 1.f ? value : (value > 0.f ? value : defaultValue) * multiplier;
    };
    return MuzzleSmoke{
        direction ? direction : settings.smokeDirection,
        scaleOrDefault(settings.smokeScale, 1.f, hider),
        settings.initialSpeedScale * (speedScale >= 0.f ? speedScale : 1.f),
        scaleOrDefault(settings.smokeParticleCount, 15.f, countScale >= 0.f ? countScale : 1.f),
        forwardOffsetBb,
    };
}

void emitFirstPersonSmoke(BaseActorRenderContext& context, LocalPlayer& player, GunVisual const& visual,
    anim::Snapshot const& pose, float fov) {
    auto& client = context.mClientInstance;
    auto const& settings = visual.muzzleSettings;
    if (!settings || settings->type != pack::MuzzleFlash::Type::Renew || !settings->firstPersonSmoke
        || client.getOptions().getPlayerViewPerspective() != 0) return;
    auto shots = anim::takeWorldMuzzleShots(pose.world, *pose.gun, true);
    if (shots.empty()) return;

    auto const& packs = TaczMod::getInstance().gunPacks();
    auto const* entry = packs.gun(*pose.gun);
    auto item = nbt::readGun(player.getSelectedItem());
    if (!entry || !item || item->gunId != *pose.gun) return;
    auto smoke = resolveMuzzleSmoke(packs, entry->data, item->attachments, *settings);
    if (!smoke) return;

    auto rotation = player.getRotation(); // pitch in x, yaw in z
    auto camToWorld = glm::rotate(glm::mat4(1.f), glm::radians(-(rotation.z + 180.f)), glm::vec3(0, 1, 0));
    camToWorld = glm::rotate(camToWorld, glm::radians(-rotation.x), glm::vec3(1, 0, 0));
    auto back = glm::vec3(camToWorld[2]);
    auto directions = pack::resolveWorldSmokeDirections(smoke->direction, glm::vec3(camToWorld[0]), glm::vec3(camToWorld[1]), back);

    auto head = player.getHeadPos();
    auto interpolated = player.getInterpolatedPosition(context.mFrameAlpha);
    auto current = player.getPosition();
    auto eye = glm::vec3(head.x, head.y, head.z)
        + glm::vec3(interpolated.x - current.x, interpolated.y - current.y, interpolated.z - current.z);
    auto position = eye - 0.7f * back;
    if (auto muzzle = muzzleOffsetCache.get({pose.world, pose.shellEpoch, resourceSerial, pose.dimension}, pose.frame, *pose.gun)) {
        position = eye + glm::vec3(camToWorld * glm::vec4(muzzle->tracerView, 0.f));
    }
    position -= back * (smoke->forwardOffsetBb / 16.f + 0.12f);

    auto id = settings->firstPersonSmoke->toString();
    auto worldFov = aim::worldRenderFov().value_or(fov);
    auto fovScale = pack::firstPersonWorldParticleScale(fov, worldFov);
    auto smokeSize = (smoke->size > 0.f ? smoke->size : 1.f) * fovScale;
    auto smokeSpeed = smoke->speed * fovScale;
    auto now = shellWallMillis();
    for (auto at : shots) {
        if (now - at > model::muzzle::DurationMs) continue;
        if (emitRuntimeParticle(client, id, Vec3{position.x, position.y, position.z},
            settings->scale, smokeSize, smokeSpeed, smoke->count, directions) && firstPersonSmokeSerial != resourceSerial) {
            firstPersonSmokeSerial = resourceSerial;
            logger().info("[runtime-particle] emitted fp id={} pos=({:.3f},{:.3f},{:.3f}) dirs={} spread={}",
                id, position.x, position.y, position.z, directions.count, directions.spread);
        }
    }
}

bool drawGun(ItemInHandRenderer& renderer, BaseActorRenderContext& context, HandTurnBase const& handBase) {
    auto callStart=std::chrono::steady_clock::now();
    auto session = shooter::worldToken();
    if (!session) return false; // menu meshes pass through without any world-service access
    auto pose = anim::snapshot();
    if (!model::canUseGunRenderResources(session, pose.world, pose.gun.has_value())) return false;
    auto& client = context.mClientInstance;
    if (!shooter::ownsClient(&client) || pose.client!=reinterpret_cast<uintptr_t>(&client)) return false;
    auto* player = client.getLocalPlayer();
    if (!player) return false;
    auto gunId = pose.gun;
    LaserPreview laserPreview;
    // Read UI state before taking the GPU cache lock so the two locks never nest here.
    if (!pose.puttingAway && model::refitview::controller().snapshot().open) {
        laserPreview.gun = refit::previewLaserColor(*gunId, "");
        for (size_t slot = 0; slot < pose.attachments.size(); ++slot) {
            if (pose.attachments[slot]) {
                laserPreview.attachments[slot] = refit::previewLaserColor(*gunId, gun::AttachmentTypes[slot].constant);
            }
        }
    }

    auto& screen = context.mScreenContext;
    auto textures = client.getTextureGroup();
    auto buffers = screen.tessellator.mBufferResourceService.lock();
    auto key = gunResourceKey(client, pose.world, textures.get(), buffers.get());
    int lighting = key.lighting;
    std::lock_guard lock(cacheMutex); // also keeps returned GunVisual alive for the whole draw
    muzzleOffsetCache.clear(); // only a successfully prepared current frame may republish it
    if (!key.ready()) {
        // Live world, but a graphics/pipeline transition can temporarily withdraw services.
        // Do not create a failed cache entry or submit through absent native services.
        if (!waitingForResources) logger().info("[gun-render] world={} resource services not ready; GPU work deferred", session);
        waitingForResources = true;
        return pose.puttingAway;
    }
    waitingForResources = false;
    int requestedSampler=debug::gunSampler.load();
    auto packGeneration=TaczMod::getInstance().gunPacks().generation();
    bindGunVisuals(key, requestedSampler, packGeneration);
    if (firstPersonResourceSerial != resourceSerial) {
        if (firstPersonResourceSerial) anim::discardShellRequests();
        releaseFirstPersonResources(resourceChange);
        firstPersonResourceSerial = resourceSerial;
    }
    int path=debug::gunRenderPath.load();
    if (counters.path!=path) { counters={}; counters.path=path; }
    auto buildsBefore=counters.builds,missesBefore=counters.cacheMisses;
    auto prepareStart=std::chrono::steady_clock::now();
    ++counters.hooks;
    if (counters.lastPose != pose.revision) ++counters.poseChanges;
    counters.lastPose = pose.revision;
    counters.animationFrame = pose.frame;
    auto* visual = visualFor(client, *gunId);
    if (!visual) {
        ++counters.invalidMeshes;
        return pose.puttingAway;
    }
    if (lastFovGun!=gunId) visual->modelFovAt.reset();
    if (lastFovGun!=gunId || lastWindowAttachments!=pose.attachments || lastWindowSlotAdapters!=pose.slotAdapters) {
        for (auto& [id,v]:cache) {
            v.windowMeshes.clear(); v.windowBatch.reset();
            if (v.muzzleAsset) v.muzzleAsset->windowMeshes.clear();
        }
        for (auto& [id,v]:attachmentCache) { v.windowMeshes.clear(); v.windowBatch.reset(); }
    }
    lastWindowAttachments=pose.attachments;
    lastWindowSlotAdapters=pose.slotAdapters;
    lastFovGun=gunId;
    auto refit=refitFrame();
    if (refit.active()) logRefitFrame(refit,*gunId);
    auto turnSample=turn::sample(client,*player,context.mFrameAlpha);
    auto inertia=turnSample.frame;
    if (refit.active()) { // the gun sits still in the refit view: fade the hand-turn lag out with the opening
        float keep=1-refit.opening;
        inertia={inertia.dx*keep,inertia.dy*keep,inertia.sx*keep,inertia.sy*keep};
    }
    auto effectivePose=model::effectiveViewTurnPose(visual->model,pose.pose,inertia);
    glm::vec2 rootTurn{inertia.sx,inertia.sy};
    auto residual=model::viewTurnResidual(inertia);
    // NOT the original TACZ implementation (Bedrock adaptation): Java TACZ keeps
    // vanilla's xBob/yBob hand lag and appends inverse -0.1 rotations. We render
    // from the pre-turn-sway hand matrix instead, then re-apply Java's net residual
    // C=Rx(a)*Ry(b)*Rx(-a)*Ry(-b) in base * projection correction * H * C * placement
    // order. Java's H is before vanilla lag: ItemInHandRendererMixin.java:34-36,
    // GunItemRendererWrapper.java:144-156,185-206. Never apply the inverse rotations
    // alone to this already-unswayed matrix. View Bobbing OFF uses the current top.
    auto selectedBase=handBase.captured.value_or(screen.camera.worldMatrixStack->top()._m.get());
    if (path==1 && !model::rigidGunPoseCompatible(pose.pose)) {
        if (!visual->warnedIncompatible) logger().warn("[gun-render] empty-name pose channel cannot be statically folded; using path 0 for this pose");
        visual->warnedIncompatible=true; path=0; counters.path=path;
    }
    auto visit=[&](model::Bone const& bone,model::Bone const* parent) { return model::gunVisibility(bone,parent,pose.renderState); };
    if (visual->frame.world.empty() || visual->frameRevision!=pose.revision || visual->frameTurn!=rootTurn) {
        model::evaluateBoneFrame(visual->model,visual->rigid,effectivePose,visit,visual->frame);
        visual->frameRevision=pose.revision;
        visual->frameTurn=rootTurn;
    }
    GunVisual* scopeAsset=nullptr;
    GunVisual* scopeAdapter=nullptr;
    GunVisual* aimAsset=nullptr;
    if (pose.attachments[0] && (pose.slotAdapters[0] || *pose.attachments[0]==pack::ResourceId{"tacz","scope_acog_ta31"})) {
        int locator=visual->model.find("scope_pos");
        if (locator>=0 && visual->frame.parentVisible[locator]) {
            auto* asset=attachmentVisualFor(client,*pose.attachments[0]);
            if (asset && asset->acog) scopeAsset=asset;
            if (pose.slotAdapters[0]) scopeAdapter=slotAdapterVisualFor(client,*pose.slotAdapters[0]);
            if (scopeAsset || scopeAdapter) aimAsset=asset;
        }
    }
    auto scopeMountOffset=scopeAdapter ? scopeAdapter->mountOffset : std::nullopt;
    bool twoSided = debug::gunTwoSided;
    if (!scopeAsset && path==0 && (!visual->mesh || pose.revision != visual->animationRevision || visual->meshTurn!=rootTurn || twoSided != visual->meshTwoSided)) {
        auto start = std::chrono::steady_clock::now();
        visual->vertices = model::bake(visual->model,visit,effectivePose,true);
        buildMesh(screen, *visual, twoSided);
        visual->animationRevision = pose.revision;
        visual->meshTurn=rootTurn;
        counters.lastMesh = pose.revision;
        double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
        // Log once per visual after 120 changing poses: CPU bake + tessellation/upload submission,
        // not asynchronous GPU execution. Unchanged/static poses reuse the buffered mesh.
        if (visual->measuredFrames < 120) {
            visual->measuredMs += ms;
            visual->maxMs = std::max(visual->maxMs, ms);
            if (++visual->measuredFrames == 120) logger().info(
                "[anim] {} mesh rebuild CPU: mean {:.3f} ms, max {:.3f} ms (120 poses, {} vertices)",
                gunId->toString(), visual->measuredMs / 120, visual->maxMs, visual->vertices.size()
            );
        }
    }
    if (path==1) ensureRigidMeshes(screen,*visual,twoSided);
    auto valid=scopeAsset || (path==0 ? visual->mesh && visual->mesh->isValid()
        : std::all_of(visual->rigidMeshes[twoSided ? 1 : 0].begin(),visual->rigidMeshes[twoSided ? 1 : 0].end(),
            [](auto const& group) { return group->mesh && group->mesh->isValid(); }));
    if (!valid) {
        ++counters.invalidMeshes;
        if (!visual->loggedInvalidMesh) logger().warn("[gun-render] path={} world={} cached native mesh invalid; no stale draw submitted",path,session);
        visual->loggedInvalidMesh=true;
        return pose.puttingAway;
    }
    visual->loggedInvalidMesh=false;
    counters.lastMesh=visual->frameRevision;
    auto prepareMs=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-prepareStart).count();

    int         materialIndex = debug::gunMaterial;
    bool alphaCompatibility=debug::gunBlend;
    bool blended=materialIndex==7 || (alphaCompatibility && visual->enableTransparency && materialIndex==6);
    if (blended) materialIndex=7;
    auto const* mat           = gunMaterial(materialIndex, renderer, client);
    if (!mat && blended && debug::gunMaterial==6) {
        if (!visual->warnedBlendFallback) logger().warn("[gun-alpha] rtx={} native held blend unavailable; explicit cutout fallback (NOT translucent equivalence)",lighting==1);
        visual->warnedBlendFallback=true; materialIndex=6; blended=false; mat=gunMaterial(6,renderer,client);
    }
    auto&       camera        = screen.camera;

    int revision = debug::renderRevision;
    bool debugChanged = revision != loggedRevision;
    if (debugChanged && debug::meshDiagnostics && path==1) {
        auto const& meshes=visual->rigidMeshes[twoSided ? 1 : 0];
        for (size_t i=0;i<meshes.size();++i) {
            auto const& g=visual->rigid.groups[i];
            inspectCachedMesh(*meshes[i]->mesh,g.bone,visual->model.bones[static_cast<size_t>(g.bone)%visual->model.bones.size()].name,meshes[i]->origin);
        }
    }
    if (debugChanged) {
        loggedRevision = revision;
        logger().info(
            "Gun render: material {} ({}, {}), two-sided {}, first-person flag {}",
            materialIndex,
            materialName(materialIndex),
            mat ? "valid" : "MISSING",
            twoSided,
            static_cast<bool>(screen.isDrawingFirstPersonObjects)
        );
        logger().info(
            "Camera pos {} fwd {} right {} up {} fov {:.2f}",
            str(camera.mPosition),
            str(camera.mForward),
            str(camera.mRight),
            str(camera.mUp),
            static_cast<float>(camera.mFov)
        );
        logger().info("View {}", str(camera.viewMatrixStack->stack->back()._m.get()));
        logger().info("World {}", str(camera.worldMatrixStack->stack->back()._m.get()));
        logger().info("Proj {}", str(camera.projectionMatrixStack->stack->back()._m.get()));
        logger().info("Gun transform {}", str(visual->transform));
        logger().info("[gun-alpha-state] path={} rtx={} compatibility={} displayTransparency={} material={} blended={} opaqueGroups={} alphaGroups={} nativePipelineVariant=true (not a GPU validation)",
            path,lighting==1,alphaCompatibility,visual->enableTransparency,materialIndex,blended,visual->opaqueGroups.size(),visual->alphaGroups.size());
        if (auto* pointer=std::get_if<mce::TexturePtr>(&visual->texture)) {
            std::shared_ptr<BedrockTextureData const> data=pointer->mClientTexture;
            logger().info("[gun-sampling] mode={} rtx={} texture={}x{} metadataMips={} UV normalization={}x{} (sampler filter/wrap opaque in SDK; metadata is not a GPU capture)",
                boundSampler,lighting==1,data ? data->mTextureDescription->mWidth : 0,data ? data->mTextureDescription->mHeight : 0,
                data ? data->mTextureDescription->mMipCount : 0,visual->model.textureWidth,visual->model.textureHeight);
        }
        auto const* info = mat ? mat->mRenderMaterialInfoPtr.get() : nullptr;
        auto const* material = info ? info->mPtr.get() : nullptr;
        if (material) logger().info("[gun-depth] material={} test={} func={} writeMask={} bias={} slopeBias={} cameraNear={} cameraFar={} (legacy descriptor; GPU pipeline may override)",
            material->mFullMaterialName.get(),material->depthStencilStateDescription->depthTestEnabled,
            static_cast<int>(material->depthStencilStateDescription->depthFunc),
            static_cast<int>(material->depthStencilStateDescription->depthWriteMask),
            material->mDepthBias,material->mSlopeScaledDepthBias,camera.mZNear,camera.mZFar);
        if (material) logger().info("[gun-blend-descriptor] enable={} src={} dst={} alphaSrc={} alphaDst={} depthWriteMask={} (read-only; RenderDragon pipeline may override)",
            material->blendStateDescription->enableBlend,static_cast<int>(material->blendStateDescription->blendSource),
            static_cast<int>(material->blendStateDescription->blendDestination),static_cast<int>(material->blendStateDescription->alphaSource),
            static_cast<int>(material->blendStateDescription->alphaDestination),static_cast<int>(material->depthStencilStateDescription->depthWriteMask));
    }
    if (!mat) return true; // keep vanilla hidden so a missing material is obvious in game

    // Normal uses vanilla held entity materials so fallback Lit reads actor light.
    // PBR backends retain moving-block materials, without isDrawingMovingBlock.
    // Sample vanilla actor-local light in every backend, never force (15,15).
    model::setupHeldLighting(renderer,screen,context,*player);

    // During the first-person pass the world matrix on top of the stack is the inverse view
    // rotation (logged in 0.2.2: it equals the camera basis), so multiplying onto it places the
    // gun in view space. push() copies the top. Bind the ref directly: a temporary
    // MatrixStackRef would pop in its destructor, and the manual pop below would then underflow.
    auto aiming = aim::snapshot();
    bool sameAimGun = !pose.puttingAway && aiming.world == session && aiming.gun == gunId
        && aiming.resources==packGeneration;
    auto progress = sameAimGun ? aiming.progress : 0.f;
    auto viewProgress = sameAimGun ? aiming.viewProgress : 0.f;
    auto aimView=aimAsset ? model::scope::aimInverse(visual->model,aimAsset->model,scopeMountOffset) : visual->ironView;
    auto placement = model::firstPersonAimTransform(visual->idleView, aimView, viewProgress,visual->ads.path);
    if (refit.active()) {
        auto viewOf=[&](int type) -> glm::mat4 const& {
            return type>=0 && type<model::refitview::SlotCount ? visual->refitViews[static_cast<size_t>(type)] : visual->refitWhole;
        };
        placement=model::refitPlacement(placement,{visual->idleView,aimView,viewOf(refit.state.from),viewOf(refit.state.to),
            viewProgress,visual->ads.path,refit.opening,model::refitview::easeOutCubic(refit.state.transition)});
    }
    if (scopeAsset) {
        auto const& packs=TaczMod::getInstance().gunPacks();
        auto* attachment=packs.attachment(*pose.attachments[0]);
        auto* display=attachment && attachment->index.display ? packs.attachmentDisplay(*attachment->index.display) : nullptr;
        float heightProgress=visual->ads.path ? visual->ads.path->y.evaluate(viewProgress) : viewProgress;
        if (display) placement[3].y-=display->idleScopeHeightAdjust/16.f*(1-heightProgress);
    }
    placement = model::applyConstraint(placement,model::constraintTransform(visual->model,effectivePose),
        model::refitConstraintWeight(viewProgress,refit.opening));
    glm::quat cameraRotation{1,0,0,0};
    if (auto it = pose.pose.find("camera"); !refit.active() && cameraBonesEnabled(client) && it != pose.pose.end() && it->second.rotation)
        cameraRotation = model::scaledCameraRotation(model::cameraBoneRotation(*it->second.rotation),progress,sameAimGun ? aiming.ironZoom : 1.f);
    auto nativeProjection = camera.projectionMatrixStack->top()._m.get();
    auto nativeFov = model::projectionFov(nativeProjection);
    auto curve=visual->ads.fov ? visual->ads.fov->model : std::nullopt;
    auto zoomFov=sameAimGun ? aiming.zoomModelFov : visual->zoomModelFov;
    auto desired=model::modelAimFov(visual->idleModelFov,zoomFov,progress,curve);
    float fov = visual->idleModelFov;
    if (nativeFov > 0) {
        auto now = std::chrono::steady_clock::now();
        if (!visual->modelFovAt || now - *visual->modelFovAt > std::chrono::seconds(1)
            || sameAimGun!=visual->lastAimGun || (sameAimGun && aiming.resetSerial!=visual->aimResetSerial))
            visual->modelFov.reset(visual->idleModelFov);
        double dt = visual->modelFovAt ? std::chrono::duration<double>(now - *visual->modelFovAt).count() : 0;
        auto smoothed = visual->modelFov.update(desired, dt);
        fov = std::clamp(pack::adsFovSmooth(curve) ? smoothed : desired,1.f,179.f);
        visual->modelFovAt = now;
    } else {
        visual->modelFovAt.reset(); // invalid native projection is left untouched by correction
    }
    visual->lastAimGun=sameAimGun;
    visual->aimResetSerial=sameAimGun ? aiming.resetSerial : 0;
    // RenderDragon may already have captured the projection for this pass. A temporary
    // Camera stack edit need not reach renderMesh. P_native * correction == P_model;
    // place the correction in the consumed per-draw transform (also honored by RTX).
    auto projectionCorrection=model::modelProjectionTransform(nativeProjection,fov,debug::gunDepthMode);
    auto modelView=glm::mat4_cast(cameraRotation)*residual*placement;
    auto transform = projectionCorrection*modelView;
    if (!debug::freezePose || !visual->frozen) {
        visual->transform = transform;
        visual->modelView = modelView;
        visual->capturedDepthMode = debug::gunDepthMode;
    }
    visual->frozen = debug::freezePose;
    if (nativeFov>0 && !pose.puttingAway && pose.dimension==static_cast<int>(player->getDimensionId())
        && anim::effectScopeCurrent(pose.world,pose.shellEpoch) && visual->muzzleBone>=0) {
        if (auto worldFov=aim::worldRenderFov()) muzzleOffsetCache.publish(
            {pose.world,pose.shellEpoch,resourceSerial,pose.dimension},pose.frame,*gunId,
            visual->modelView*visual->frame.world[visual->muzzleBone],fov,*worldFov);
    }
    if (debug::meshDiagnostics && path==0 && !scopeAsset) {
        auto& d=visual->diagnostics;
        auto clip=nativeProjection*camera.viewMatrixStack->top()._m.get()*selectedBase*visual->transform;
        auto now=std::chrono::steady_clock::now();
        if (d.revision!=revision) { d.previous.clear(); d.hasClip=false; d.frames=d.changes=d.topologyChanges=0; d.maxDelta=d.maxClipDelta=0; d.revision=revision; d.at=now; }
        d.previousHash=d.hash; d.hash=model::positionHash(visual->vertices);
        if (!d.previous.empty()) {
            auto delta=model::positionDelta(d.previous,visual->vertices);
            if (delta<0) ++d.topologyChanges; else d.maxDelta=std::max(d.maxDelta,delta);
            d.changes+=d.hash!=d.previousHash;
        }
        if (d.hasClip) d.maxClipDelta=std::max(d.maxClipDelta,model::matrixDelta(clip,d.previousClip));
        d.previous=visual->vertices; d.previousClip=clip; d.hasClip=true; ++d.frames;
        if (now-d.at>=std::chrono::seconds(1)) {
            // Inspect the current documented byte vector, without forcing HAL
            // generation or interpreting the SDK's empty VertexLayout.
            auto const& raw=visual->mesh->mRawData.get();
            d.rawBytes=raw.size(); d.rawHash=14695981039346656037ull;
            for (auto byte:raw) { d.rawHash^=byte; d.rawHash*=1099511628211ull; }
            auto repeat=model::bake(visual->model,visit,effectivePose,true);
            float magnitude=0;
            for (auto const& v:visual->vertices) for (int axis=0;axis<3;++axis) magnitude=std::max(magnitude,std::abs(v.pos[axis]));
            logger().info("[mesh-jitter] path=0 world={} freeze={} frames={} changes={} topologyChanges={} hash={:016x} previousHash={:016x} maxAbsPos={:.9g} consecutiveMaxDelta={:.9g} repeatMaxDelta={:.9g} tessellatorMaxDelta={:.9g} clipMatrixMaxDelta={:.9g} rawBytes={} rawHash={:016x} viewTranslation={} worldTranslation={} nativePacking=unknown frame=model-blocks cpuPosition=float32",
                session,debug::freezePose.load(),d.frames,d.changes,d.topologyChanges,d.hash,d.previousHash,magnitude,d.maxDelta,
                model::positionDelta(visual->vertices,repeat),d.uploadDelta,d.maxClipDelta,d.rawBytes,d.rawHash,
                str(glm::vec3(camera.viewMatrixStack->top()._m.get()[3])),str(glm::vec3(selectedBase[3])));
            d.at=now; d.frames=d.changes=d.topologyChanges=0; d.maxDelta=d.maxClipDelta=0;
        }
    }
    if (debug::meshDiagnostics && path==1 && !scopeAsset) {
        auto& d=visual->diagnostics;
        auto now=std::chrono::steady_clock::now();
        if (d.revision!=revision) { d.previousBones.clear(); d.maxDelta=0; d.revision=revision; d.at=now; }
        if (d.previousBones.size()==visual->frame.world.size()) for (size_t i=0;i<d.previousBones.size();++i)
            d.maxDelta=std::max(d.maxDelta,model::matrixDelta(d.previousBones[i],visual->frame.world[i]));
        d.previousBones=visual->frame.world;
        if (now-d.at>=std::chrono::seconds(1)) {
            logger().info("[mesh-jitter] path=1 world={} freeze={} immutableLocalHash={:016x} boneMatrixMaxDelta={:.9g} poseRev={} groups={} noAnimatedVertexUpload=true nativePacking=unknown",
                session,debug::freezePose.load(),visual->localHash,d.maxDelta,pose.revision,visual->rigid.groups.size());
            d.at=now; d.maxDelta=0;
        }
    }
    if (progress < .9f) visual->loggedAimProjection = false;
    if ((progress >= .999f && !visual->loggedAimProjection) || debugChanged) {
        auto mv = camera.viewMatrixStack->top()._m.get()*selectedBase*visual->transform;
        auto ndc = model::sightProjection(visual->model,effectivePose,mv,nativeProjection);
        glm::mat4 sight(1);
        for (int i : visual->model.path(visual->model.find("iron_view"))) {
            auto it = effectivePose.find(visual->model.bones[i].name);
            sight *= model::partTransform(visual->model.bones[i],it == effectivePose.end() ? nullptr : &it->second);
        }
        auto clip = nativeProjection*mv*sight*glm::vec4(0,0,0,1);
        logger().info("[ads-projection] world={} nativeFov={:.3f} targetFov={:.3f} modelFov={:.3f} viewProgress={:.4f} ironOriginClip=({:.6f},{:.6f},{:.6f},{:.6f}) sightAxisNDC=({:.6f},{:.6f}) depthMode={} capturedDepthMode={} freeze={} nativeP22={:.9g} nativeP32={:.9g} projectionViaModel=true",
            session,nativeFov,desired,fov,viewProgress,clip.x,clip.y,clip.z,clip.w,ndc.x,ndc.y,debug::gunDepthMode.load(),visual->capturedDepthMode,debug::freezePose.load(),nativeProjection[2][2],nativeProjection[3][2]);
        visual->loggedAimProjection = true;
    }
    auto world            = camera.worldMatrixStack->push(false);
    world.stack->_isDirty = true;
    world.mat->_m         = selectedBase * visual->transform; // base * projection correction * H * C * placement

    TextureVariant const& texture = (materialIndex == 4 || materialIndex == 5) ? TextureVariant{}
        : alphaCompatibility && !blended ? visual->cutoutTexture : visual->texture;
    auto drawStart=std::chrono::steady_clock::now();
    size_t gunCalls=0,armCalls=0;
    std::optional<ScopeFrame> scope;
    try {
        if (scopeAsset) scope=scopeFrame(screen,*visual,*scopeAsset,selectedBase,refit.active() ? 0.f : progress,scopeMountOffset); // no sight window while the gun is shown in the refit view
        if (scope) {
            gunCalls+=drawScope(renderer,context,*scopeAsset,*scope,twoSided,materialIndex,alphaCompatibility);
            model::scope::Batch batch;
            std::vector<WindowDraw> draws;
            auto drawGroup=[&](size_t i) {
                if (scope->merged) appendWindowGroup(*visual,i,scope->clipFromGun,scope->window,*scope,batch,draws);
                else gunCalls+=drawWindowGroup(screen,*visual,i,scope->clipFromGun,scope->window,twoSided,*mat,texture,*scope);
            };
            if (blended) {
                for (auto i:visual->opaqueGroups) drawGroup(i);
                for (auto i:visual->alphaGroups) drawGroup(i);
            } else for (size_t i=0;i<visual->rigid.groups.size();++i) drawGroup(i);
            if (scope->merged) gunCalls+=drawWindowBatch(screen,*visual,std::move(batch),draws,twoSided,*mat,texture,*scope);
        } else if (path==0) {
            visual->mesh->renderMesh(screen, *mat, texture, 0, visual->vertexCount, OffscreenCaptureDescription{}, nullptr);
            ++gunCalls; ++counters.draws;
        } else {
            auto const& meshes=visual->rigidMeshes[twoSided ? 1 : 0];
            auto drawGroup=[&](size_t i) {
                auto const& group=visual->rigid.groups[i];
                if (drawRigidGroup(screen,visual->frame,group.bone,*meshes[i],*mat,texture)) {
                    ++gunCalls; ++counters.draws;
                }
            };
            if (blended) {
                // Stable original DFS order within each phase. Every group still
                // uses the same native blend material, as Java's display flag does.
                for (auto i:visual->opaqueGroups) drawGroup(i);
                for (auto i:visual->alphaGroups) drawGroup(i);
            } else for (size_t i=0;i<visual->rigid.groups.size();++i) drawGroup(i);
        }
        // Empty installations take the original draw path without asset work or draws.
        if (std::any_of(pose.attachments.begin(),pose.attachments.end(),[](auto const& id) { return id.has_value(); }))
            gunCalls+=drawAttachments(renderer,context,*visual,pose,path,twoSided,materialIndex,alphaCompatibility,scope.has_value());
        // TACZ delegates skin draws until AFTER the gun's draw, on the same captured pose
        // stack. Arms keep their own texture/material and append only their bone matrices.
        if (pose.dimension==static_cast<int>(player->getDimensionId())) {
            drawShells(renderer,context,*visual,pose,selectedBase,projectionCorrection,materialIndex);
            drawMuzzle(renderer,context,*visual,pose,selectedBase,projectionCorrection,scope ? &*scope : nullptr);
        }
        auto skinBefore = skinEvaluationMetrics();
        // Java GunItemRendererWrapper: setRenderHand(false) while the raw opening progress is not 0.
        if (refit.state.opening<=0) armCalls=drawPlayerArms(screen, client, *player, renderer, context, visual->model, visual->armPaths,
            visual->frame, session, resourceSerial, lighting);
        auto skinAfter = skinEvaluationMetrics();
        counters.skin.totalMs += skinAfter.totalMs - skinBefore.totalMs;
        counters.skin.callSiteMs += skinAfter.callSiteMs - skinBefore.callSiteMs;
        counters.skin.metadataMs += skinAfter.metadataMs - skinBefore.metadataMs;
        counters.skin.protectedReadMs += skinAfter.protectedReadMs - skinBefore.protectedReadMs;
        counters.skin.diagnosticMs += skinAfter.diagnosticMs - skinBefore.diagnosticMs;
        counters.skin.formatMs += skinAfter.formatMs - skinBefore.formatMs;
        counters.skin.lockMs += skinAfter.lockMs - skinBefore.lockMs;
        counters.skin.calls += skinAfter.calls - skinBefore.calls;
        counters.skin.fullEvaluations += skinAfter.fullEvaluations - skinBefore.fullEvaluations;
        counters.skin.cacheHits += skinAfter.cacheHits - skinBefore.cacheHits;
        counters.skin.nativeChecks += skinAfter.nativeChecks - skinBefore.nativeChecks;
        counters.skin.formats += skinAfter.formats - skinBefore.formats;
        counters.skin.readCalls += skinAfter.readCalls - skinBefore.readCalls;
        counters.skin.queryCalls += skinAfter.queryCalls - skinBefore.queryCalls;
        counters.skin.lockAttempts += skinAfter.lockAttempts - skinBefore.lockAttempts;
        counters.skin.lockBusy += skinAfter.lockBusy - skinBefore.lockBusy;
        counters.skin.pixelCopies += skinAfter.pixelCopies - skinBefore.pixelCopies;
        counters.skin.pixelBytes += skinAfter.pixelBytes - skinBefore.pixelBytes;
        drawLaserBeams(renderer, context, *player, *visual, pose, laserPreview);
    } catch (...) {
        pop(world);
        throw;
    }
    pop(world);
    if (!pose.puttingAway && pose.dimension == static_cast<int>(player->getDimensionId()))
        emitFirstPersonSmoke(context, *player, *visual, pose, fov);
    auto now=std::chrono::steady_clock::now();
    auto drawMs=std::chrono::duration<double,std::milli>(now-drawStart).count();
    auto totalMs=std::chrono::duration<double,std::milli>(now-callStart).count();
    ++counters.frames; counters.armDraws+=armCalls;
    if (scope) {
        ++counters.scopeFrames; counters.scopeUploads+=scope->uploads;
        counters.scopeMaxUploads=std::max(counters.scopeMaxUploads,scope->uploads);
        for (size_t i=0;i<scope->ms.size();++i) {
            counters.scopeMs[i]+=scope->ms[i];
            counters.scopeMaxMs[i]=std::max(counters.scopeMaxMs[i],scope->ms[i]);
        }
    }
    counters.totalMs+=totalMs; counters.maxMs=std::max(counters.maxMs,totalMs);
    counters.prepareMs+=prepareMs; counters.drawMs+=drawMs;
    bool steady=counters.cacheMisses==missesBefore && (path==0 || counters.builds==buildsBefore);
    if (steady && !debug::meshDiagnostics && counters.warmFrames<120) {
        counters.warmMs+=totalMs; counters.warmMax=std::max(counters.warmMax,totalMs);
        counters.warmPrepare+=prepareMs; counters.warmDraw+=drawMs;
        if (++counters.warmFrames==120) logger().info(
            "[gun-perf] path={} rtx={} N=120 steady CPU mean={:.3f} max={:.3f} prepareMean={:.3f} gunAndArmDrawMean={:.3f} ms lastGunCalls={} lastArmCalls={} GPU-not-timed",
            path,lighting==1,counters.warmMs/120,counters.warmMax,counters.warmPrepare/120,counters.warmDraw/120,gunCalls,armCalls);
    }
    auto elapsed=std::chrono::duration<double>(now-counters.start).count();
    if (elapsed>=1) {
        if (scope) logger().info("[scope-window] world={} client={} gun={} attachment=tacz:scope_acog_ta31 packGeneration={} frame={} backend={} path={} perf={} p={} O={} W={} groups={} triangles={} affectedTriangles={} outputTriangles={} uploads={} reusedBuffers={} timedFrames={} uploadsMean={:.2f} uploadsMax={} boundsMean={:.4f} boundsMax={:.4f} clipMean={:.4f} clipMax={:.4f} uploadMean={:.4f} uploadMax={:.4f} submitMean={:.4f} submitMax={:.4f} bufferedEndMean={:.4f} bufferedEndMax={:.4f} batchMean={:.4f} batchMax={:.4f} ms geometry=current-frame timings=interval-per-frame GPU-not-timed",
            pose.world,pose.client,gunId->toString(),packGeneration,pose.frame,lighting,path,scope->merged ? 1 : 0,progress,scope->ocular.size(),scope->window.size(),
            scope->groups,scope->stats.triangles,scope->stats.intersecting,scope->stats.output,scope->uploads,scope->reused,
            counters.scopeFrames,double(counters.scopeUploads)/counters.scopeFrames,counters.scopeMaxUploads,
            counters.scopeMs[0]/counters.scopeFrames,counters.scopeMaxMs[0],counters.scopeMs[1]/counters.scopeFrames,counters.scopeMaxMs[1],
            counters.scopeMs[2]/counters.scopeFrames,counters.scopeMaxMs[2],counters.scopeMs[3]/counters.scopeFrames,counters.scopeMaxMs[3],
            counters.scopeMs[4]/counters.scopeFrames,counters.scopeMaxMs[4],counters.scopeMs[5]/counters.scopeFrames,counters.scopeMaxMs[5]);
        logger().info("[gun-render] path={} rtx={} deferred={} seconds={:.2f} frames={} hooks={} builds={} gunDrawCalls={} armDrawCalls={} gunCallsPerFrame={:.2f} lastGunCalls={} cacheHits={} cacheMisses={} CPUmean={:.3f} CPUmax={:.3f} prepareMean={:.3f} gunAndArmDrawMean={:.3f} ms poseChanges={} animFrame={} poseRev={} matrixRev={} invalidMeshes={} groups={} firstPerson={} meshDiagnostics={} skinEvalMean={:.6f} skinEvalCalls={} skinLookupMean={:.6f} skinMetadataMean={:.6f} skinProtectedReadMean={:.6f} skinDiagnosticMean={:.6f} skinFormatMean={:.6f} skinLockMean={:.6f} skinFullEvals={} skinCacheHits={} skinNativeChecks={} skinFormats={} skinReadCalls={} skinVQCalls={} skinLockAttempts={} skinLockBusy={} skinPixelCopies={} skinPixelBytes={} skinTiming=nested-ms-per-frame trace=call-site-only GPU-not-timed",
            path,lighting==1,lighting==2,elapsed,counters.frames,counters.hooks,counters.builds,counters.draws,counters.armDraws,
            double(counters.draws)/counters.frames,gunCalls,counters.cacheHits,counters.cacheMisses,counters.totalMs/counters.frames,counters.maxMs,
            counters.prepareMs/counters.frames,counters.drawMs/counters.frames,counters.poseChanges,counters.animationFrame,counters.lastPose,
            counters.lastMesh,counters.invalidMeshes,visual->rigid.groups.size(),static_cast<bool>(screen.isDrawingFirstPersonObjects),debug::meshDiagnostics.load(),
            counters.skin.callSiteMs/counters.frames,counters.skin.calls,counters.skin.totalMs/counters.frames,
            counters.skin.metadataMs/counters.frames,counters.skin.protectedReadMs/counters.frames,
            counters.skin.diagnosticMs/counters.frames,counters.skin.formatMs/counters.frames,counters.skin.lockMs/counters.frames,
            counters.skin.fullEvaluations,counters.skin.cacheHits,counters.skin.nativeChecks,counters.skin.formats,
            counters.skin.readCalls,counters.skin.queryCalls,counters.skin.lockAttempts,counters.skin.lockBusy,
            counters.skin.pixelCopies,counters.skin.pixelBytes);
        counters.start=now;
        counters.hooks=counters.builds=counters.draws=counters.poseChanges=counters.invalidMeshes=0;
        counters.cacheHits=counters.cacheMisses=counters.frames=counters.armDraws=0;
        counters.totalMs=counters.maxMs=counters.prepareMs=counters.drawMs=0;
        counters.skin = {};
        counters.scopeFrames=counters.scopeUploads=counters.scopeMaxUploads=0;
        counters.scopeMs={}; counters.scopeMaxMs={};
    }
    return true;
}

// Caller holds cacheMutex. A failed draw may recover while the same resources are bound.
bool thirdPersonFallback(std::string_view reason) {
    if (thirdPersonFallbackSerial != resourceSerial) {
        thirdPersonFallbackSerial = resourceSerial;
        logger().warn("[3p-gun] vanilla fallback: {}", reason);
    }
    return false;
}

bool droppedItemFallback(std::string_view reason) {
    if (droppedItemFailureSerial != resourceSerial) {
        droppedItemFailureSerial = resourceSerial;
        logger().warn("[drop-render] vanilla fallback: {}", reason);
    }
    return false;
}

bool itemFrameFallback(std::string_view reason) {
    if (itemFrameFailureSerial != resourceSerial) {
        itemFrameFailureSerial = resourceSerial;
        logger().warn("[frame-render] vanilla fallback: {}", reason);
    }
    return false;
}

bool paperDollSlungFallback(std::string_view reason) {
    if (paperDollSlungFailureSerial != resourceSerial) {
        paperDollSlungFailureSerial = resourceSerial;
        logger().warn("[3p-paperdoll-slung] render skipped: {}", reason);
    }
    return false;
}

// Caller holds cacheMutex and retains the texture and buffer services during the draw.
bool ensureRenderResourceScope(model::RenderResourceKey const& key, pack::GunPackRegistry const& packs) {
    if (key.world != shooter::worldToken() || !key.ready()) return false;
    bindGunVisuals(key, debug::gunSampler.load(), packs.generation());
    return true;
}

bool prepareThirdPersonMeshes(ScreenContext& screen, GunVisual& asset, bool twoSided) {
    ensureRigidMeshes(screen, asset, twoSided, false);
    auto const& meshes = asset.rigidMeshes[twoSided ? 1 : 0];
    return std::all_of(meshes.begin(), meshes.end(), [](auto const& group) { return group->mesh && group->mesh->isValid(); });
}

std::string describeThirdPersonHand(glm::mat4 const& raw, glm::mat4 const& normalized,
    BaseActorRenderContext const& context, Actor const& entity) {
    auto scale = model::matrixBasisScale(raw);
    auto actor = entity.getInterpolatedPosition(context.mFrameAlpha);
    auto camera = context.mImpl->mCameraPosition.get();
    // The world stack is camera-relative. Express the raw hand position relative to the actor.
    auto pos = glm::vec3(raw[3]) - glm::vec3(actor.x - camera.x, actor.y - camera.y, actor.z - camera.z);
    return fmt::format("basisScale=({:.3f},{:.3f},{:.3f}) "
        "basisX=({:.2f},{:.2f},{:.2f}) basisY=({:.2f},{:.2f},{:.2f}) basisZ=({:.2f},{:.2f},{:.2f}) pos=({:.2f},{:.2f},{:.2f})",
        scale.x, scale.y, scale.z, normalized[0].x, normalized[0].y, normalized[0].z,
        normalized[1].x, normalized[1].y, normalized[1].z, normalized[2].x, normalized[2].y, normalized[2].z,
        pos.x, pos.y, pos.z);
}

struct MountedAssets {
    int bone = -1;
    GunVisual* attachment = nullptr;
    GunVisual* adapter = nullptr;
};
using MountedAttachments = std::array<MountedAssets, gun::RenderAttachmentSlots>;

void drawThirdPersonLaserBeams(ItemInHandRenderer& renderer, BaseActorRenderContext& context, Actor& entity,
    GunVisual const& visual, model::BoneFrame const& tpFrame, MountedAttachments const& mounted,
    gun::NbtReader const& read, std::string const& gunId, LaserPreview const& preview) {
    if (thirdPersonLaserFailureSerial == resourceSerial) return;
    LaserDraw draw{renderer, context, entity};
    try {
        int bone = visual.laserBone;
        // Functional bones hide their own cubes. Their parents control whether the effect is visible.
        if (bone >= 0 && tpFrame.parentVisible[bone]) {
            if (auto dimensions = model::laser::thirdPersonDimensions(visual.laserConfig)) {
                int color = model::laser::resolveColor(preview.gun,
                    gun::laser::resolve(gun::laser::readGunColor(read), visual.laserConfig));
                draw.emit(tpFrame.world[bone], *dimensions, color);
            }
        }
        for (size_t slot = 0; slot < mounted.size(); ++slot) {
            auto const& assets = mounted[slot];
            if (!assets.attachment || assets.attachment->laserBones.empty()) continue;
            auto const& attachment = *assets.attachment;
            auto dimensions = model::laser::thirdPersonDimensions(attachment.laserConfig);
            if (!dimensions) continue;
            int color = model::laser::resolveColor(preview.attachments[slot],
                gun::laser::resolve(gun::laser::readAttachmentColor(read, gun::AttachmentTypes[slot].constant),
                    attachment.laserConfig));
            auto placement = model::attachmentPlacement(tpFrame.world[assets.bone],
                assets.adapter ? assets.adapter->mountOffset : std::nullopt);
            for (int beamBone : attachment.laserBones) {
                if (attachment.frame.parentVisible[beamBone]) {
                    draw.emit(placement * attachment.frame.world[beamBone], *dimensions, color);
                }
            }
        }
    } catch (std::exception const& e) {
        thirdPersonLaserFailureSerial = resourceSerial;
        logger().warn("[3p-laser] resource={} render failed: {}", resourceSerial, e.what());
    }
    if (draw.submitted && thirdPersonLaserSerial != resourceSerial) {
        thirdPersonLaserSerial = resourceSerial;
        logger().info("[3p-laser] submitted {} beam(s) gun={} local={} path={}",
            draw.submitted, gunId, &entity == context.mClientInstance.getLocalPlayer(),
            draw.additive ? "additive" : "blend-fallback");
    }
}

struct DroppedPlacement {
    glm::mat4 worldMatrix;
    float bob;
};

struct ItemFramePlacement {
    glm::mat4 worldMatrix;
    BlockSource& renderSource;
    BlockPos const& worldPos;
    Vec3 const& renderPos;
    LightTexture& lightTexture;
    int facing;
    float rotation;
    bool fullbright;

    void setupLighting(ScreenContext& screen) const {
        BrightnessPair brightness;
        if (fullbright) {
            brightness.sky->mValue = 15;
            brightness.block->mValue = 15;
        } else {
            brightness = renderSource.getBrightnessPair(worldPos);
        }
        ActorShaderManager::setupShaderParameters(screen, renderSource, brightness, glm::vec4(1),
            1.f, fullbright, lightTexture, Vec2{1, 1}, Vec4{0, 0, 0, 0});
    }
};

void logItemFrameDraw(char const* kind, std::string const& id, ItemFramePlacement const& frame) {
    if (itemFrameDrawSerial != resourceSerial) {
        itemFrameDrawSerial = resourceSerial;
        logger().info("[frame-render] first draw kind={} id={} facing={} rot={:.1f} renderPos=({:.2f},{:.2f},{:.2f})",
            kind, id, frame.facing, frame.rotation, frame.renderPos.x, frame.renderPos.y, frame.renderPos.z);
    }
}

void logDroppedDraw(char const* kind, std::string const& id, float bob) {
    if (droppedItemDrawSerial != resourceSerial) {
        droppedItemDrawSerial = resourceSerial;
        logger().info("[drop-render] first draw kind={} id={} bob={:.2f}", kind, id, bob);
    }
}

struct PaperDollSlungPlacement {
    glm::mat4            modelRoot;
    model::SlungBodyPose bodyPose{};
    float                prevDiff = -1.f;
};

model::SlungBodyPose readSlungBodyPose(Actor const& actor, float alpha) {
    float const t = std::isfinite(alpha) ? std::clamp(alpha, 0.f, 1.f) : 0.f;
    bool const sneaking = actor.isSneaking() && !actor.isSleeping();
    bool const crawling = actor.isCrawling();
    bool const swimming = actor.isSwimming();
    auto const& ec = actor.getEntityContext();
    float swimAmount = (crawling || swimming) ? 1.f : 0.f;
    if (auto c = ec.tryGetComponent<SwimAmountComponent>()) {
        swimAmount = std::lerp(float(c->mSwimAmountPrev), float(c->mSwimAmount), t);
    }
    float pitchDeg = actor.getRotation().x;
    if (auto rot = ec.tryGetComponent<ActorRotationComponent>()) {
        pitchDeg = std::lerp(rot->mRotPrev->x, rot->mRot->x, t);
    }
    return {sneaking, crawling, swimming, swimAmount, pitchDeg};
}

bool drawWorldGun(ItemInHandRenderer& renderer, BaseActorRenderContext& context, Actor* entity,
    ItemStackBase const& item, bool posAndRotSetByJSON, ItemContextFlags itemFlags, bool useMatrixAsIs,
    bool renderingMainHand, nbt::GunItemState const& gunState, uint64_t world,
    DroppedPlacement const* dropped = nullptr, ItemFramePlacement const* frame = nullptr,
    std::optional<int> hotbarSlot = std::nullopt, PaperDollSlungPlacement const* paperDollSlung = nullptr) {
    auto& client = context.mClientInstance;
    if (!shooter::ownsClient(&client)) return false;
    bool uiPass = !frame && !dropped
        && (model::isThirdPersonPaperDollPass(static_cast<uint8_t>(itemFlags)) || context.mScreenContext.isDrawingUI);
    bool slung = !frame && !dropped && !renderingMainHand;
    bool localThirdPersonMainHand = !uiPass && !frame && !dropped && renderingMainHand && entity
        && entity == client.getLocalPlayer() && client.getOptions().getPlayerViewPerspective() != 0;
    std::optional<anim::Snapshot> tpAnimPose;
    if (localThirdPersonMainHand) tpAnimPose = anim::snapshot();
    LaserPreview laserPreview;
    // Read UI state before taking the GPU cache lock so the two locks never nest here.
    if (renderingMainHand && entity && entity == client.getLocalPlayer() && model::refitview::controller().snapshot().open) {
        laserPreview.gun = refit::previewLaserColor(gunState.gunId, "");
        for (size_t slot = 0; slot < gunState.attachments.size(); ++slot) {
            if (!gunState.attachments[slot].empty()) {
                laserPreview.attachments[slot] = refit::previewLaserColor(gunState.gunId, gun::AttachmentTypes[slot].constant);
            }
        }
    }

    auto& screen = context.mScreenContext;
    auto textures = client.getTextureGroup();
    auto buffers = screen.tessellator.mBufferResourceService.lock();
    auto key = gunResourceKey(client, world, textures.get(), buffers.get());

    std::lock_guard lock(cacheMutex);
    auto const& packs = TaczMod::getInstance().gunPacks();
    auto fallback = frame ? itemFrameFallback
        : dropped ? droppedItemFallback
        : paperDollSlung ? paperDollSlungFallback
        : thirdPersonFallback;
    if (!ensureRenderResourceScope(key, packs)) return fallback("world render resources unavailable");
    auto* visual = visualFor(client, gunState.gunId, false, slung ? gunState.displayId : std::nullopt, hotbarSlot);
    if (hotbarSlot && !visual) return false;
    auto const* gunEntry = packs.gun(gunState.gunId);
    if (!visual || !gunEntry) return fallback("gun visual unavailable");

    // readGun resolves the raw installed slots from this stack's mUserData.
    auto attachments = pack::resolveRenderAttachments(packs, gunState.attachments);
    model::GunRenderState renderState;
    renderState.bulletInBarrel = gunEntry->data.bolt != pack::Bolt::OpenBolt && gunState.barrel;
    renderState.ammoCount = gunState.ammo;
    model::applyAttachmentRenderState(renderState, packs, attachments);
    model::BoneFrame tpFrame;
    model::evaluateBoneFrame(visual->model, visual->rigid, animation::Pose{},
        [&](model::Bone const& bone, model::Bone const* parent) { return model::gunVisibility(bone, parent, renderState); }, tpFrame);

    bool twoSided = debug::gunTwoSided;
    size_t variant = twoSided ? 1 : 0;
    if (visual->rigid.groups.empty() || !prepareThirdPersonMeshes(screen, *visual, twoSided)) {
        return fallback("gun rigid meshes unavailable");
    }
    auto uiMaterial = [&](bool blended) -> mce::MaterialPtr const* {
        auto const& mat = blended ? renderer.mMatBlendBlock.get() : renderer.mMatAlphaBlock.get();
        return mat.mRenderMaterialInfoPtr ? &mat : nullptr;
    };
    auto const* cutout = uiPass ? uiMaterial(false) : gunMaterial(6, renderer, client);
    if (!cutout) return fallback("held cutout material unavailable");
    auto const* blend = debug::gunBlend && visual->enableTransparency
        ? (uiPass ? uiMaterial(true) : gunMaterial(7, renderer, client))
        : nullptr;

    MountedAttachments mounted{};
    auto const& tag = item.mUserData;
    gun::NbtReader read = [&](auto const& path, auto const& name, int mode) { return nbt::readNbt(tag.get(), path, name, mode); };
    auto gunId = gunState.gunId.toString();
    for (size_t slot = 0; slot < attachments.size(); ++slot) {
        if (!attachments[slot]) continue;
        auto const& type = gun::AttachmentTypes[slot];
        int bone = visual->model.find(std::string(type.serialized) + "_pos");
        if (bone < 0 || !tpFrame.parentVisible[bone]) continue;
        auto& assets = mounted[slot];
        assets.bone = bone;
        assets.attachment = attachmentVisualFor(client, *attachments[slot], false);
        if (!assets.attachment || !prepareThirdPersonMeshes(screen, *assets.attachment, twoSided)) {
            return fallback("attachment rigid meshes unavailable");
        }
        auto effective = gun::adapter::effective(gunId, type.constant, attachments[slot]->toString(), read,
            packs.ruleTags(), packs.adapterRules());
        auto adapterId = effective ? pack::ResourceId::parse(*effective) : std::nullopt;
        if (adapterId && packs.slotAdapter(*adapterId)) {
            assets.adapter = slotAdapterVisualFor(client, *adapterId, false);
            if (!assets.adapter || !prepareThirdPersonMeshes(screen, *assets.adapter, twoSided)) {
                return fallback("slot adapter rigid meshes unavailable");
            }
        }
    }

    auto rawTop = screen.camera.worldMatrixStack->top()._m.get();
    glm::mat4 placement;
    if (frame) {
        frame->setupLighting(screen);
        placement = frame->worldMatrix * model::fixedPlacement(visual->model, visual->fixedScale);
    } else {
        model::setupHeldLighting(renderer, screen, context, *entity);
        if (dropped) {
            placement = dropped->worldMatrix * model::groundPlacement(visual->model, visual->groundScale);
        } else if (paperDollSlung) {
            if (hotbarSlot && !visual->hotbarShow.contains(*hotbarSlot)) return false;
            auto const& show = hotbarSlot ? visual->hotbarShow.at(*hotbarSlot) : visual->offhandShow;
            placement = paperDollSlung->modelRoot
                * model::layerGunShowInModelSpace(paperDollSlung->bodyPose, show.pos, show.rotate, show.scale)
                * model::fixedPlacement(visual->model, visual->fixedScale);
        } else if (slung) {
            float alpha = context.mFrameAlpha;
            auto position = entity->getInterpolatedPosition(alpha);
            auto camera = context.mImpl->mCameraPosition.get();
            // Shift the current feet Y by the same interpolation delta as the actor position.
            float feetY = entity->getAABB().min.y + (position.y - entity->getPosition().y);
            glm::vec3 feet{position.x - camera.x, feetY - camera.y, position.z - camera.z};
            auto const& show = hotbarSlot ? visual->hotbarShow.at(*hotbarSlot) : visual->offhandShow;
            placement = model::offhandGunShowTransform(feet, entity->getInterpolatedBodyRot(alpha),
                readSlungBodyPose(*entity, alpha), show.pos, show.rotate, show.scale)
                * model::fixedPlacement(visual->model, visual->fixedScale);
        } else {
            placement = model::thirdPersonJavaHandMatrix(rawTop)
                * model::thirdPersonPlacement(visual->model, visual->thirdPersonScale);
        }
    }
    auto worldMatrix = screen.camera.worldMatrixStack->push(false);
    worldMatrix.stack->_isDirty = true;
    size_t gunDraws = 0, attachmentDraws = 0, adapterDraws = 0;
    try {
        worldMatrix.mat->_m = placement;
        auto const& meshes = visual->rigidMeshes[variant];
        auto drawGroup = [&](size_t i) {
            gunDraws += drawRigidGroup(screen, tpFrame, visual->rigid.groups[i].bone, *meshes[i],
                blend ? *blend : *cutout, blend ? visual->texture : visual->cutoutTexture);
        };
        if (blend) {
            for (size_t i : visual->opaqueGroups) drawGroup(i);
            for (size_t i : visual->alphaGroups) drawGroup(i);
        } else {
            for (size_t i = 0; i < meshes.size(); ++i) drawGroup(i);
        }
        auto drawMounted = [&](GunVisual const& asset, glm::mat4 const& placement) {
            auto matrix = screen.camera.worldMatrixStack->push(false);
            matrix.stack->_isDirty = true;
            matrix.mat->_m = matrix.mat->_m.get() * placement;
            bool drawn = false;
            try {
                auto const& groups = asset.rigidMeshes[variant];
                for (size_t i = 0; i < groups.size(); ++i) {
                    if (drawRigidGroup(screen, asset.frame, asset.rigid.groups[i].bone, *groups[i], *cutout, asset.cutoutTexture)) drawn = true;
                }
            } catch (...) { pop(matrix); throw; }
            pop(matrix);
            return drawn;
        };
        for (auto const& assets : mounted) {
            if (assets.bone < 0) continue;
            auto const& locator = tpFrame.world[assets.bone];
            if (assets.adapter) adapterDraws += drawMounted(*assets.adapter, model::attachmentPlacement(locator));
            if (!assets.attachment->vertices.empty()) {
                attachmentDraws += drawMounted(*assets.attachment,
                    model::attachmentPlacement(locator, assets.adapter ? assets.adapter->mountOffset : std::nullopt));
            }
        }
        if (!uiPass && !frame && !dropped && renderingMainHand && (gunDraws || attachmentDraws || adapterDraws)) {
            drawThirdPersonLaserBeams(renderer, context, *entity, *visual, tpFrame, mounted, read, gunId, laserPreview);
        }
    } catch (...) { pop(worldMatrix); throw; }
    pop(worldMatrix);
    if (!gunDraws && !attachmentDraws && !adapterDraws) return fallback("no visible rigid groups");
    if (localThirdPersonMainHand) {
        if (tpAnimPose && tpAnimPose->world == world && tpAnimPose->gun == gunState.gunId && !tpAnimPose->puttingAway) {
            drawThirdPersonShells(context, *visual, *tpAnimPose, tpFrame, placement, *cutout);
        }
        auto shots = anim::takeWorldMuzzleShots(world, gunState.gunId);
        auto const& settings = visual->muzzleSettings;
        int bone = visual->muzzleBone;
        if (!shots.empty() && settings
            && settings->type == pack::MuzzleFlash::Type::Renew && bone >= 0 && tpFrame.parentVisible[bone]) {
            auto camera = context.mImpl->mCameraPosition.get();
            auto muzzle = placement * tpFrame.world[bone];
            auto origin = muzzle[3];
            Vec3 pos{camera.x + origin.x, camera.y + origin.y, camera.z + origin.z};
            auto smoke = resolveMuzzleSmoke(packs, gunEntry->data, gunState.attachments, *settings);
            std::optional<pack::WorldSmokeDirections> directions;
            if (settings->thirdPersonSmoke && smoke) {
                auto basis = model::normalizeMatrixBasisScale(muzzle);
                directions = pack::resolveWorldSmokeDirections(smoke->direction,
                    glm::vec3(basis[0]), glm::vec3(basis[1]), glm::vec3(basis[2]));
            }
            float flashScale = settings->scale * pack::attachmentFlashScale(packs, gunEntry->data, gunState.attachments);
            auto now = shellWallMillis();
            for (auto at : shots) {
                if (now - at > model::muzzle::DurationMs) continue;
                if (directions) {
                    emitRuntimeParticle(client, settings->thirdPersonSmoke->toString(), pos, settings->scale,
                        smoke->size, smoke->speed, smoke->count, directions);
                }
                if (settings->thirdPersonFlash && flashScale > 0.f)
                    emitRuntimeParticle(client, settings->thirdPersonFlash->toString(), pos, flashScale,
                        settings->smokeScale, settings->initialSpeedScale, settings->smokeParticleCount);
            }
        }
    }
    if (frame) {
        logItemFrameDraw("gun", gunId, *frame);
    } else if (dropped) {
        logDroppedDraw("gun", gunId, dropped->bob);
    } else if (paperDollSlung) {
        if (paperDollSlungDrawSerial != resourceSerial) {
            paperDollSlungDrawSerial = resourceSerial;
            auto basisScale = model::matrixBasisScale(paperDollSlung->modelRoot);
            logger().info("[3p-paperdoll-slung] first draw kind={} slot={} gun={} sneaking={} basisScale=({:.3f},{:.3f},{:.3f}) prevDiff={:.4f}",
                hotbarSlot ? "hotbar" : "offhand", hotbarSlot.value_or(-1), gunId, entity->isSneaking(),
                basisScale.x, basisScale.y, basisScale.z, paperDollSlung->prevDiff);
        }
    } else if (hotbarSlot) {
        if (thirdPersonHotbarDrawSerial != resourceSerial) {
            thirdPersonHotbarDrawSerial = resourceSerial;
            logger().info("[3p-hotbar] first draw slot={} gun={} local={}",
                *hotbarSlot, gunId, entity == client.getLocalPlayer());
        }
    } else if (slung) {
        if (thirdPersonOffhandDrawSerial != resourceSerial) {
            thirdPersonOffhandDrawSerial = resourceSerial;
            auto const& [pos, rotate, scale] = visual->offhandShow;
            logger().info("[3p-offhand] first draw gun={} local={} pos=({},{},{}) rot=({},{},{}) scale=({},{},{})",
                gunId, entity == client.getLocalPlayer(), pos[0], pos[1], pos[2], rotate[0], rotate[1], rotate[2],
                scale[0], scale[1], scale[2]);
        }
    } else if (uiPass) {
        if (thirdPersonPaperDollDrawSerial != resourceSerial) {
            thirdPersonPaperDollDrawSerial = resourceSerial;
            auto scale = model::matrixBasisScale(rawTop);
            logger().info("[3p-paperdoll] first draw gun={} mainHand={} flags=0x{:x} basisScale=({:.3f},{:.3f},{:.3f})",
                gunId, renderingMainHand, static_cast<uint8_t>(itemFlags), scale.x, scale.y, scale.z);
        }
    } else if (thirdPersonDrawSerial != resourceSerial) {
        thirdPersonDrawSerial = resourceSerial;
        logger().info("[3p-gun] first draw gun={} local={} mainHand={} flags=0x{:x} json={} matrixAsIs={} attachments={} adapters={} {}",
            gunId, entity == client.getLocalPlayer(), renderingMainHand, static_cast<uint8_t>(itemFlags), posAndRotSetByJSON,
            useMatrixAsIs, attachmentDraws, adapterDraws,
            describeThirdPersonHand(rawTop, model::normalizeMatrixBasisScale(rawTop), context, *entity));
    }
    return true;
}

void drawThirdPersonHotbar(ItemInHandRenderer& renderer, BaseActorRenderContext& context, Player& player,
    bool renderingMainHand, uint64_t world) {
    // The offhand pass supplies the draw when the selected main-hand stack is empty.
    bool mainHandEmpty = player.getSelectedItem().isNull();
    if (renderingMainHand == mainHandEmpty) return;
    auto const& inventory = player.getInventory();
    int selected = player.getSelectedItemSlot();
    int slots = std::min(9, inventory.getContainerSize());
    for (int slot = 0; slot < slots; ++slot) {
        if (slot == selected) continue;
        auto const& item = inventory.getItem(slot);
        if (item.isNull()) continue;
        if (auto gunState = nbt::readGun(item)) {
            drawWorldGun(renderer, context, &player, item, false, ItemContextFlags::None, false,
                false, *gunState, world, nullptr, nullptr, slot);
        }
    }
}

// Caller holds cacheMutex. The rest frame is shared with mounted attachments or owned by the ammo cache.
bool drawWorldItem(ItemInHandRenderer& renderer, BaseActorRenderContext& context, GunVisual& visual,
    glm::mat4 const& worldMatrix, auto const& setupLighting, bool uiPass = false) {
    auto& client = context.mClientInstance;
    auto& screen = context.mScreenContext;
    auto const* cutout = uiPass
        ? (renderer.mMatAlphaBlock.get().mRenderMaterialInfoPtr ? &renderer.mMatAlphaBlock.get() : nullptr)
        : gunMaterial(6, renderer, client);
    bool twoSided = debug::gunTwoSided;
    if (!cutout || !prepareThirdPersonMeshes(screen, visual, twoSided)) return false;

    setupLighting(screen);
    auto matrix = screen.camera.worldMatrixStack->push(false);
    matrix.stack->_isDirty = true;
    bool drawn = false;
    try {
        matrix.mat->_m = worldMatrix;
        auto const& meshes = visual.rigidMeshes[twoSided ? 1 : 0];
        for (size_t i = 0; i < meshes.size(); ++i) {
            if (drawRigidGroup(screen, visual.frame, visual.rigid.groups[i].bone, *meshes[i], *cutout, visual.cutoutTexture)) {
                drawn = true;
            }
        }
    } catch (...) { pop(matrix); throw; }
    pop(matrix);
    return drawn;
}

enum class FirstPersonHand { Main, Offhand, NativeOffhand };

bool drawFirstPersonPackItem(ItemInHandRenderer& renderer, BaseActorRenderContext& context, Actor& entity,
    pack::ItemIdentity const& identity, FirstPersonHand hand, uint64_t world) {
    auto& client = context.mClientInstance;
    if (!world || !shooter::ownsClient(&client)) return false;

    auto& screen = context.mScreenContext;
    auto textures = client.getTextureGroup();
    auto buffers = screen.tessellator.mBufferResourceService.lock();
    auto key = gunResourceKey(client, world, textures.get(), buffers.get());
    std::lock_guard lock(cacheMutex);
    auto const& packs = TaczMod::getInstance().gunPacks();
    if (!ensureRenderResourceScope(key, packs)) return false;

    bool offhand = hand != FirstPersonHand::Main;
    bool attachment = identity.kind == pack::ItemKind::Attachment;
    if (offhand && firstPersonOffhandSerial != resourceSerial) {
        firstPersonOffhandSerial = resourceSerial;
        auto kind = identity.kind == pack::ItemKind::Gun ? "gun" : attachment ? "attachment" : "ammo";
        logger().info("[fp-offhand] handled kind={} id={} native={}",
            kind, identity.id.toString(), hand == FirstPersonHand::NativeOffhand);
    }
    if (identity.kind == pack::ItemKind::Gun) return false;

    auto* visual = attachment ? attachmentVisualFor(client, identity.id, false) : ammoVisualFor(client, packs, identity.id);
    if (!visual || (attachment && visual->vertices.empty())) return false;
    auto placement = attachment ? model::firstPersonAttachmentPlacement() : model::firstPersonAmmoPlacement();
    if (offhand) {
        auto mirror = glm::scale(glm::mat4(1.f), {-1.f, 1.f, 1.f});
        placement = mirror * placement * mirror;
    }
    auto base = hand == FirstPersonHand::NativeOffhand
        ? nativeFirstPersonBase.value_or(screen.camera.worldMatrixStack->top()._m.get())
        : screen.camera.worldMatrixStack->top()._m.get();
    if (!drawWorldItem(renderer, context, *visual, base * placement,
        [&](ScreenContext& s) { model::setupHeldLighting(renderer, s, context, entity); })) return false;

    auto& drawSerial = attachment ? firstPersonAttachmentDrawSerial : firstPersonAmmoDrawSerial;
    if (!offhand && drawSerial != resourceSerial) {
        drawSerial = resourceSerial;
        logger().info("[fp-item] first draw kind={} id={}", attachment ? "attachment" : "ammo", identity.id.toString());
    }
    return true;
}

void logFirstPersonOffhandFailure(std::string_view reason) {
    std::lock_guard lock(cacheMutex);
    if (firstPersonOffhandFailureSerial == resourceSerial) return;
    firstPersonOffhandFailureSerial = resourceSerial;
    logger().error("[fp-offhand] render failed: {}", reason);
}

bool handleFirstPersonOffhand(ItemInHandRenderer& renderer, BaseActorRenderContext& context, Actor& entity,
    ItemStack const& item, FirstPersonHand hand, uint64_t world) {
    try {
        if (workbenchrender::isWorkbenchItem(item)) {
            auto& screen = context.mScreenContext;
            auto& stack = screen.camera.worldMatrixStack.get();
            if (hand == FirstPersonHand::NativeOffhand && nativeFirstPersonBase && !stack.stack->empty()) {
                auto matrix = stack.push(false);
                matrix.stack->_isDirty = true;
                matrix.mat->_m = *nativeFirstPersonBase;
                bool drawn = false;
                try {
                    drawn = workbenchrender::renderItem(context, item, workbenchrender::ItemPose::FirstPersonLeft, true);
                } catch (...) { pop(matrix); throw; }
                pop(matrix);
                return drawn;
            }
            return workbenchrender::renderItem(context, item, workbenchrender::ItemPose::FirstPersonLeft, true);
        }
        auto identity = nbt::readItemIdentity(item);
        if (!identity) return false;
        if (hand == FirstPersonHand::NativeOffhand && identity->kind == pack::ItemKind::Gun) return true;
        return drawFirstPersonPackItem(renderer, context, entity, *identity, hand, world);
    } catch (std::exception const& e) {
        logFirstPersonOffhandFailure(e.what());
    } catch (...) {
        logFirstPersonOffhandFailure("unknown render exception");
    }
    return false;
}

bool drawThirdPersonItem(ItemInHandRenderer& renderer, BaseActorRenderContext& context, Actor& entity,
    ItemContextFlags flags, bool mainHand, pack::ResourceId const& id, GunVisual& visual, glm::mat4 const& placement,
    char const* kind, std::optional<uint64_t>& drawSerial) {
    auto rawTop = context.mScreenContext.camera.worldMatrixStack->top()._m.get();
    auto hand = model::thirdPersonJavaHandMatrix(rawTop);
    bool uiPass = model::isThirdPersonPaperDollPass(static_cast<uint8_t>(flags)) || context.mScreenContext.isDrawingUI;
    if (!drawWorldItem(renderer, context, visual, hand * placement, [&](ScreenContext& screen) {
        model::setupHeldLighting(renderer, screen, context, entity);
    }, uiPass)) return false;
    if (!uiPass && drawSerial != resourceSerial) {
        drawSerial = resourceSerial;
        logger().info("[3p-item] first draw kind={} id={} local={} mainHand={} flags=0x{:x} {}",
            kind, id.toString(), &entity == context.mClientInstance.getLocalPlayer(), mainHand, static_cast<uint8_t>(flags),
            describeThirdPersonHand(rawTop, model::normalizeMatrixBasisScale(rawTop), context, entity));
    }
    return true;
}

bool drawThirdPersonAttachment(ItemInHandRenderer& renderer, BaseActorRenderContext& context, Actor& entity,
    ItemContextFlags flags, bool mainHand, pack::ResourceId const& id) {
    auto* visual = attachmentVisualFor(context.mClientInstance, id, false);
    return visual && !visual->vertices.empty() && drawThirdPersonItem(renderer, context, entity, flags, mainHand, id,
        *visual, model::thirdPersonAttachmentPlacement(model::defaultThirdPersonHandAlignment()),
        "attachment", thirdPersonAttachmentDrawSerial);
}

bool drawThirdPersonAmmo(ItemInHandRenderer& renderer, BaseActorRenderContext& context, Actor& entity,
    ItemContextFlags flags, bool mainHand, pack::ResourceId const& id, pack::GunPackRegistry const& packs) {
    auto* visual = ammoVisualFor(context.mClientInstance, packs, id);
    return visual && drawThirdPersonItem(renderer, context, entity, flags, mainHand, id,
        *visual, model::thirdPersonPlacement(visual->model, visual->thirdPersonScale, model::defaultThirdPersonHandAlignment()),
        "ammo", thirdPersonAmmoDrawSerial);
}

bool drawThirdPersonStandaloneItem(ItemInHandRenderer& renderer, BaseActorRenderContext& context, Actor& entity,
    ItemContextFlags flags, bool mainHand, pack::ItemIdentity const& identity, uint64_t world) {
    auto& client = context.mClientInstance;
    if (identity.kind == pack::ItemKind::Gun || !shooter::ownsClient(&client)) return false;
    auto textures = client.getTextureGroup();
    auto buffers = context.mScreenContext.tessellator.mBufferResourceService.lock();
    auto key = gunResourceKey(client, world, textures.get(), buffers.get());

    std::lock_guard lock(cacheMutex);
    auto const& packs = TaczMod::getInstance().gunPacks();
    if (!ensureRenderResourceScope(key, packs)) return false;
    if (identity.kind == pack::ItemKind::Attachment) {
        return drawThirdPersonAttachment(renderer, context, entity, flags, mainHand, identity.id);
    }
    return drawThirdPersonAmmo(renderer, context, entity, flags, mainHand, identity.id, packs);
}

bool drawDroppedStandaloneItem(BaseActorRenderContext& context, ItemActor& actor, pack::ItemIdentity const& identity,
    uint64_t world, DroppedPlacement const& dropped) {
    if (identity.kind == pack::ItemKind::Gun) return false;
    auto& client = context.mClientInstance;
    auto textures = client.getTextureGroup();
    auto buffers = context.mScreenContext.tessellator.mBufferResourceService.lock();
    auto key = gunResourceKey(client, world, textures.get(), buffers.get());
    std::lock_guard lock(cacheMutex);
    auto const& packs = TaczMod::getInstance().gunPacks();
    if (!ensureRenderResourceScope(key, packs)) return droppedItemFallback("world render resources unavailable");

    bool attachment = identity.kind == pack::ItemKind::Attachment;
    auto* visual = attachment ? attachmentVisualFor(client, identity.id, false) : ammoVisualFor(client, packs, identity.id);
    if (!visual || visual->rigid.groups.empty()) return false;
    auto placement = attachment ? model::groundAttachmentPlacement() : model::groundPlacement(visual->model, visual->groundScale);
    auto& renderer = context.mItemInHandRenderer;
    if (!drawWorldItem(renderer, context, *visual, dropped.worldMatrix * placement, [&](ScreenContext& screen) {
        model::setupHeldLighting(renderer, screen, context, actor);
    })) return false;
    logDroppedDraw(attachment ? "attachment" : "ammo", identity.id.toString(), dropped.bob);
    return true;
}

bool drawItemFrameStandaloneItem(BaseActorRenderContext& context, pack::ItemIdentity const& identity,
    uint64_t world, ItemFramePlacement const& frame) {
    if (identity.kind == pack::ItemKind::Gun) return false;
    auto& client = context.mClientInstance;
    auto textures = client.getTextureGroup();
    auto buffers = context.mScreenContext.tessellator.mBufferResourceService.lock();
    auto key = gunResourceKey(client, world, textures.get(), buffers.get());
    std::lock_guard lock(cacheMutex);
    auto const& packs = TaczMod::getInstance().gunPacks();
    if (!ensureRenderResourceScope(key, packs)) return itemFrameFallback("world render resources unavailable");

    bool attachment = identity.kind == pack::ItemKind::Attachment;
    auto* visual = attachment ? attachmentVisualFor(client, identity.id, false) : ammoVisualFor(client, packs, identity.id);
    if (!visual || visual->rigid.groups.empty()) return false;
    auto placement = attachment ? model::fixedAttachmentPlacement() : model::fixedPlacement(visual->model, visual->fixedScale);
    if (!drawWorldItem(context.mItemInHandRenderer, context, *visual, frame.worldMatrix * placement,
        [&](ScreenContext& screen) { frame.setupLighting(screen); })) return false;
    logItemFrameDraw(attachment ? "attachment" : "ammo", identity.id.toString(), frame);
    return true;
}

void probeNativeFirstPersonItem(BaseActorRenderContext& context, ItemStack const& item, uint8_t flags,
    bool renderingMainHand, uint64_t world) {
    auto& client = context.mClientInstance;
    if (!world || !shooter::ownsClient(&client)) return;
    auto textures = client.getTextureGroup();
    auto buffers = context.mScreenContext.tessellator.mBufferResourceService.lock();
    auto key = gunResourceKey(client, world, textures.get(), buffers.get());
    std::lock_guard lock(cacheMutex);
    if (!ensureRenderResourceScope(key, TaczMod::getInstance().gunPacks()) || firstPersonOffhandProbeSerial == resourceSerial) return;
    firstPersonOffhandProbeSerial = resourceSerial;
    logger().info("[fp-offhand-probe] renderItem mainHand={} flags=0x{:x} item={}",
        renderingMainHand, flags, item.isNull() ? "minecraft:air" : item.getTypeName());
}

void probeNativeFirstPersonObject(BaseActorRenderContext& context, pack::ItemIdentity const& identity,
    bool mainNull, float localX, bool isOffhand, ItemContextFlags flags, uint64_t world) {
    auto& client = context.mClientInstance;
    auto textures = client.getTextureGroup();
    auto buffers = context.mScreenContext.tessellator.mBufferResourceService.lock();
    auto key = gunResourceKey(client, world, textures.get(), buffers.get());
    std::lock_guard lock(cacheMutex);
    if (!ensureRenderResourceScope(key, TaczMod::getInstance().gunPacks()) || firstPersonObjectProbeSerial == resourceSerial) return;
    firstPersonObjectProbeSerial = resourceSerial;
    auto kind = identity.kind == pack::ItemKind::Gun ? "gun" : identity.kind == pack::ItemKind::Attachment ? "attachment" : "ammo";
    logger().info("[fp-offhand-obj] mainNull={} localX={:.2f} isOffhand={} flags=0x{:x} kind={} id={}",
        mainNull, localX, isOffhand, static_cast<uint8_t>(flags), kind, identity.id.toString());
}

void probeThirdPersonNonHand(BaseActorRenderContext& context, ItemStack const& item, uint8_t flags,
    bool posAndRotSetByJSON, bool useMatrixAsIs, uint64_t world) {
    auto identity = nbt::readItemIdentity(item);
    auto& client = context.mClientInstance;
    if (!identity || !shooter::ownsClient(&client)) return;
    auto textures = client.getTextureGroup();
    auto buffers = context.mScreenContext.tessellator.mBufferResourceService.lock();
    auto key = gunResourceKey(client, world, textures.get(), buffers.get());
    std::lock_guard lock(cacheMutex);
    if (!ensureRenderResourceScope(key, TaczMod::getInstance().gunPacks()) || thirdPersonNonHandSerial == resourceSerial) return;
    thirdPersonNonHandSerial = resourceSerial;
    auto kind = identity->kind == pack::ItemKind::Gun ? "gun" : identity->kind == pack::ItemKind::Ammo ? "ammo" : "attachment";
    logger().info("[3p-nonhand] flags=0x{:x} kind={} id={} json={} matrixAsIs={}",
        flags, kind, identity->id.toString(), posAndRotSetByJSON, useMatrixAsIs);
}

LL_TYPE_INSTANCE_HOOK(
    DroppedItemHook,
    ll::memory::HookPriority::Normal,
    ItemRenderer,
    &ItemRenderer::$render,
    void,
    BaseActorRenderContext& renderContext,
    ActorRenderData&        entityRenderData
) {
    Actor* actor = entityRenderData.mActor;
    if (entityRenderData.mIsInUI || !actor) return origin(renderContext, entityRenderData);
    auto world = shooter::worldToken();
    auto& context = renderContext;
    if (!world || !context.mImpl || !shooter::ownsClient(&context.mClientInstance)) return origin(renderContext, entityRenderData);

    ItemStack const* item = entityRenderData.mItemStack;
    if (actor->getEntityTypeId() != ActorType::ItemEntity) return origin(renderContext, entityRenderData);
    auto& itemActor = static_cast<ItemActor&>(*actor);
    if (itemActor.mIsInItemFrame) return origin(renderContext, entityRenderData);
    if (!item) item = &static_cast<ItemActor const&>(itemActor).mItem.get();

    try {
        auto gunState = nbt::readGun(*item);
        auto identity = gunState ? std::nullopt : nbt::readItemIdentity(*item);
        bool const isWorkbench = !gunState && !identity && workbenchrender::isWorkbenchItem(*item);
        auto& stack = context.mScreenContext.camera.worldMatrixStack.get();
        if ((gunState || identity || isWorkbench) && !stack.stack->empty()) {
            // Bedrock supplies the camera-relative render position, including pickup motion.
            auto const& position = entityRenderData.position.get();
            auto bobSpin = model::droppedItemBobSpin(static_cast<float>(itemActor.mAge) + context.mFrameAlpha,
                itemActor.mBobOffs);
            auto base = glm::translate(stack.top()._m.get(), {position.x, position.y, position.z});
            // The pickup animation also shrinks the item actor as it approaches the collector.
            auto scale = std::lerp(itemActor.mScalePrev, itemActor.mScale, context.mFrameAlpha);
            base = glm::scale(base, glm::vec3(scale));
            base = glm::translate(base, {0, bobSpin.y, 0});
            DroppedPlacement dropped{glm::rotate(base, bobSpin.yawRad, {0, 1, 0}), bobSpin.y};
            if (gunState) {
                if (drawWorldGun(context.mItemInHandRenderer, context, actor, *item, false, ItemContextFlags::None,
                    false, false, *gunState, world, &dropped)) return;
            } else if (isWorkbench) {
                model::setupHeldLighting(context.mItemInHandRenderer, context.mScreenContext, context, itemActor);
                auto matrix = stack.push(false);
                matrix.stack->_isDirty = true;
                matrix.mat->_m = dropped.worldMatrix;
                bool drawn = false;
                try {
                    drawn = workbenchrender::renderItem(context, *item, workbenchrender::ItemPose::Ground, false);
                } catch (...) { pop(matrix); throw; }
                pop(matrix);
                if (drawn) return;
            } else if (drawDroppedStandaloneItem(context, itemActor, *identity, world, dropped)) return;
        }
    } catch (std::exception const& e) {
        std::lock_guard lock(cacheMutex);
        droppedItemFallback(e.what());
    } catch (...) {
        std::lock_guard lock(cacheMutex);
        droppedItemFallback("unknown render exception");
    }
    origin(renderContext, entityRenderData);
}

LL_TYPE_INSTANCE_HOOK(
    ItemFrameGunHook,
    ll::memory::HookPriority::Normal,
    BlockActorRenderDispatcher,
    static_cast<BlockActorRenderSignature>(&BlockActorRenderDispatcher::render),
    void,
    BaseActorRenderContext&               entityRenderContext,
    BlockSource&                          renderSource,
    IVanillaRenderBlockActorComponent&    renderComponent,
    Block const&                          block,
    Vec3 const&                           renderPos,
    BlockPos const&                       worldPos,
    bool                                  renderAlphaLayer,
    mce::MaterialPtr const&               forcedMat,
    mce::ClientTexture const*             forceTex,
    int                                   breakingAmount,
    std::optional<dragon::RenderMetadata> renderMetadata
) {
    auto nativeDraw = [&] {
        origin(entityRenderContext, renderSource, renderComponent, block, renderPos, worldPos,
            renderAlphaLayer, forcedMat, forceTex, breakingAmount, std::move(renderMetadata));
    };
    auto world = shooter::worldToken();
    if (!world || renderAlphaLayer) return nativeDraw();
    auto const& name = block.getBlockType().mNameInfo->mFullName->getString();
    auto& context = entityRenderContext;
    if (gun::workbench::isGunSmithTableBlockName(name)) {
        if (!context.mImpl || !shooter::ownsClient(&context.mClientInstance)) return nativeDraw();
        try {
            if (auto const* blockActor = renderSource.getBlockEntity(worldPos)) {
                if (workbenchrender::renderWorldBlockActor(context, const_cast<BlockActor&>(*blockActor), renderSource)) {
                    return;
                }
            }
        } catch (std::exception const& e) {
            std::lock_guard lock(cacheMutex);
            itemFrameFallback(e.what());
        } catch (...) {
            std::lock_guard lock(cacheMutex);
            itemFrameFallback("unknown render exception");
        }
        return nativeDraw();
    }
    if (!gun::isItemFrameBlockName(name)) return nativeDraw();

    if (!context.mImpl || !shooter::ownsClient(&context.mClientInstance)) return nativeDraw();

    try {
        auto const* blockActor = renderSource.getBlockEntity(worldPos);
        if (blockActor && (blockActor->isTypeOrDerived(BlockActorType::ItemFrame)
            || blockActor->isTypeOrDerived(BlockActorType::GlowItemFrame))) {
            auto const& frameActor = static_cast<ItemFrameBlockActor const&>(*blockActor);
            ItemInstance const& framedItem = frameActor.mItem.get();
            auto gunState = nbt::readGun(framedItem);
            auto identity = gunState ? std::nullopt : nbt::readItemIdentity(framedItem);
            bool const isWorkbench = !gunState && !identity && workbenchrender::isWorkbenchItem(framedItem);
            auto& stack = context.mScreenContext.camera.worldMatrixStack.get();
            auto* light = context.mClientInstance.getLightTexture();
            if ((gunState || identity || isWorkbench) && light && !stack.stack->empty()) {
                auto facing = block.getState<int>(VanillaStates::FacingDirection()).value_or(2);
                float rotation = frameActor.mRotation;
                bool fullbright = frameActor.mIgnoreLighting || name == "minecraft:glow_frame" || name == "glow_frame";
                auto base = glm::translate(stack.top()._m.get(), {renderPos.x, renderPos.y, renderPos.z});
                ItemFramePlacement frame{base * model::itemFrameSurfaceTransform(facing, rotation), renderSource,
                    worldPos, renderPos, *light, facing, rotation, fullbright};
                // The chunk mesh already contains the frame. A successful draw replaces its item pass.
                if (gunState) {
                    if (drawWorldGun(context.mItemInHandRenderer, context, nullptr, framedItem, false,
                        ItemContextFlags::None, false, false, *gunState, world, nullptr, &frame)) return;
                } else if (isWorkbench) {
                    frame.setupLighting(context.mScreenContext);
                    auto matrix = stack.push(false);
                    matrix.stack->_isDirty = true;
                    matrix.mat->_m = frame.worldMatrix;
                    bool drawn = false;
                    try {
                        drawn = workbenchrender::renderItem(context, framedItem, workbenchrender::ItemPose::Fixed, false);
                    } catch (...) { pop(matrix); throw; }
                    pop(matrix);
                    if (drawn) return;
                } else if (drawItemFrameStandaloneItem(context, *identity, world, frame)) return;
            }
        }
    } catch (std::exception const& e) {
        std::lock_guard lock(cacheMutex);
        itemFrameFallback(e.what());
    } catch (...) {
        std::lock_guard lock(cacheMutex);
        itemFrameFallback("unknown render exception");
    }
    nativeDraw();
}

LL_TYPE_INSTANCE_HOOK(
    ThirdPersonGunHook,
    ll::memory::HookPriority::Normal,
    ItemInHandRenderer,
    &ItemInHandRenderer::renderItem,
    void,
    BaseActorRenderContext& renderContext,
    Actor&                  entity,
    ItemStack const&        item,
    bool                    posAndRotSetByJSON,
    ItemContextFlags        itemFlags,
    bool                    useMatrixAsIs,
    bool                    renderingMainHand
) {
    auto nativeDraw = [&] {
        origin(renderContext, entity, item, posAndRotSetByJSON, itemFlags, useMatrixAsIs, renderingMainHand);
    };
    auto flags = static_cast<uint8_t>(itemFlags);
    auto world = shooter::worldToken();
    if (inNativeFirstPersonRender) probeNativeFirstPersonItem(renderContext, item, flags, renderingMainHand, world);
    if ((flags & static_cast<uint8_t>(ItemContextFlags::FirstPersonPass)) && !renderingMainHand) {
        if (handleFirstPersonOffhand(*this, renderContext, entity, item, FirstPersonHand::NativeOffhand, world)) return;
    }
    bool worldPass = model::isThirdPersonWorldPass(flags);
    bool paperDollPass = model::isThirdPersonPaperDollPass(flags) && entity.isPlayer();
    if (inNativeFirstPersonRender || (!worldPass && !paperDollPass)) return nativeDraw();
    if (!world) return nativeDraw();
    bool inHand = (flags & static_cast<uint8_t>(ItemContextFlags::InHand)) != 0 || paperDollPass;
    if (worldPass && inHand && renderContext.mImpl && shooter::ownsClient(&renderContext.mClientInstance) && entity.isPlayer()) {
        try {
            drawThirdPersonHotbar(*this, renderContext, static_cast<Player&>(entity), renderingMainHand, world);
        } catch (std::exception const& e) {
            std::lock_guard lock(cacheMutex);
            thirdPersonFallback(e.what());
        } catch (...) {
            std::lock_guard lock(cacheMutex);
            thirdPersonFallback("unknown hotbar render exception");
        }
    }
    bool slungGun = false;
    try {
        if (!inHand) {
            probeThirdPersonNonHand(renderContext, item, flags, posAndRotSetByJSON, useMatrixAsIs, world);
        } else if (auto gunState = nbt::readGun(item)) {
            if (paperDollPass && !renderingMainHand) return;
            slungGun = !renderingMainHand;
            if (drawWorldGun(*this, renderContext, &entity, item, posAndRotSetByJSON, itemFlags, useMatrixAsIs,
                renderingMainHand, *gunState, world)) return;
        } else if (auto identity = nbt::readItemIdentity(item)) {
            if (!renderingMainHand && entity.isPlayer()
                && nbt::readGun(static_cast<Player const&>(entity).getSelectedItem()).has_value()) return;
            if (drawThirdPersonStandaloneItem(*this, renderContext, entity, itemFlags, renderingMainHand, *identity, world)) return;
        } else if (workbenchrender::isWorkbenchItem(item)) {
            if (!renderingMainHand && entity.isPlayer()
                && nbt::readGun(static_cast<Player const&>(entity).getSelectedItem()).has_value()) return;
            model::setupHeldLighting(*this, renderContext.mScreenContext, renderContext, entity);
            auto const pose = renderingMainHand
                                ? workbenchrender::ItemPose::ThirdPersonRight
                                : workbenchrender::ItemPose::ThirdPersonLeft;
            if (workbenchrender::renderItem(renderContext, item, pose, false)) return;
        }
    } catch (std::exception const& e) {
        std::lock_guard lock(cacheMutex);
        thirdPersonFallback(e.what());
    } catch (...) {
        std::lock_guard lock(cacheMutex);
        thirdPersonFallback("unknown render exception");
    }
    if (!slungGun) nativeDraw();
}

float compareWithPreviousRenderTransform(Player const& player, glm::mat4 const& modelRoot) {
    auto const& previous = player.mPreviousRenderTransform.get();
    if (!previous.has_value()) return -1.f;
    glm::mat4 const expected = (*previous) * glm::scale(glm::mat4(1.f), glm::vec3(16.f));
    float maxDiff = 0.f;
    for (int col = 0; col < 4; ++col) {
        for (int row = 0; row < 4; ++row) {
            float const actual = modelRoot[col][row];
            float const target = expected[col][row];
            if (!std::isfinite(actual) || !std::isfinite(target)) return -1.f;
            maxDiff = std::max(maxDiff, std::abs(actual - target));
        }
    }
    return maxDiff;
}

void drawPaperDollSlungGuns(BaseActorRenderContext& renderContext, ActorRenderData const& actorRenderData,
    Player& player, uint64_t world) {
    auto& screen = renderContext.mScreenContext;
    auto& stack = screen.camera.worldMatrixStack.get();
    if (stack.stack->empty()) return;

    auto const entryMatrix = stack.top()._m.get();
    auto const& pos = actorRenderData.position.get();
    float const alpha = renderContext.mFrameAlpha;
    float const bodyYaw = player.getInterpolatedBodyRot(alpha);
    auto const dmgGlide = ActorRenderData::getDamageOrGlidingXYRotation(player, alpha, false);
    auto const modelRoot = model::paperDollPlayerModelRoot(entryMatrix, {pos.x, pos.y, pos.z}, bodyYaw, dmgGlide);
    HashedString const kIsPaperdoll{"is_paperdoll"};
    auto const& isPaperdollArg = actorRenderData.mVariables.getMolangVariable(
        kIsPaperdoll.getHash(), kIsPaperdoll.c_str());
    bool const isInventoryPaperdoll = isPaperdollArg.mType == MolangScriptArgType::Float
        && float(isPaperdollArg.mPOD.mFloat) > 0.5f;
    model::SlungBodyPose const bodyPose = isInventoryPaperdoll
        ? model::SlungBodyPose{}
        : readSlungBodyPose(player, alpha);
    PaperDollSlungPlacement const slungPlacement{
        modelRoot, bodyPose, compareWithPreviousRenderTransform(player, modelRoot)};

    auto& renderer = renderContext.mItemInHandRenderer;
    auto const& offhand = player.getOffhandSlot();
    if (!offhand.isNull()) {
        if (auto gunState = nbt::readGun(offhand)) {
            drawWorldGun(renderer, renderContext, &player, offhand, false, ItemContextFlags::UIPass, false,
                false, *gunState, world, nullptr, nullptr, std::nullopt, &slungPlacement);
        }
    }

    auto const& inventory = player.getInventory();
    int const selected = player.getSelectedItemSlot();
    int const slots = std::min(9, inventory.getContainerSize());
    for (int slot = 0; slot < slots; ++slot) {
        if (slot == selected) continue;
        auto const& item = inventory.getItem(slot);
        if (item.isNull()) continue;
        if (auto gunState = nbt::readGun(item)) {
            drawWorldGun(renderer, renderContext, &player, item, false, ItemContextFlags::UIPass, false,
                false, *gunState, world, nullptr, nullptr, slot, &slungPlacement);
        }
    }
}

LL_TYPE_INSTANCE_HOOK(
    PaperDollSlungGunHook,
    ll::memory::HookPriority::Normal,
    DataDrivenRenderer,
    &DataDrivenRenderer::$render,
    void,
    BaseActorRenderContext& renderContext,
    ActorRenderData&        actorRenderData
) {
    int const depth = paperDollSlungDepth;
    struct DepthGuard {
        int& value;
        explicit DepthGuard(int& v) : value(v) { ++value; }
        ~DepthGuard() { --value; }
    } depthGuard{paperDollSlungDepth};
    origin(renderContext, actorRenderData);

    Actor* actor = actorRenderData.mActor;
    auto const world = shooter::worldToken();
    if (this->mIsAttachable || depth != 0 || actorRenderData.mItemStack != nullptr
        || !actor || !actor->isPlayer() || !renderContext.mScreenContext.isDrawingUI
        || !actor->mIsRenderingInUI || world == 0
        || !shooter::ownsClient(&renderContext.mClientInstance)) {
        return;
    }

    try {
        drawPaperDollSlungGuns(renderContext, actorRenderData, static_cast<Player&>(*actor), world);
    } catch (std::exception const& e) {
        std::lock_guard lock(cacheMutex);
        paperDollSlungFallback(e.what());
    } catch (...) {
        std::lock_guard lock(cacheMutex);
        paperDollSlungFallback("unknown render exception");
    }
}

LL_TYPE_INSTANCE_HOOK(
    FirstPersonObjectHook,
    ll::memory::HookPriority::Normal,
    ItemInHandRenderer,
    &ItemInHandRenderer::renderObject,
    void,
    BaseActorRenderContext&       renderContext,
    ItemRenderCall const&         renderObject,
    dragon::RenderMetadata const& renderMetadata,
    ItemContextFlags              itemFlags
) {
    auto interceptOffhand = [&] {
        auto world = shooter::worldToken();
        if (!world || !renderContext.mImpl || !shooter::ownsClient(&renderContext.mClientInstance)) return false;
        auto* player = renderContext.mClientInstance.getLocalPlayer();
        if (!player) return false;

        auto const& offhand = player->getOffhandSlot();
        auto identity = nbt::readItemIdentity(offhand);
        bool const isWorkbench = !identity && workbenchrender::isWorkbenchItem(offhand);
        if (!identity && !isWorkbench) return false;

        bool mainNull = player->getSelectedItem().isNull();
        auto& stack = renderContext.mScreenContext.camera.worldMatrixStack.get();
        bool hasLocal = nativeFirstPersonBaseInv && !stack.stack->empty();
        float localX = 0.f;
        if (hasLocal) {
            glm::mat4 local = *nativeFirstPersonBaseInv * stack.top()._m.get();
            localX = local[3].x;
        }
        bool isOffhand = mainNull || (hasLocal && localX < 0.f);
        if (identity) probeNativeFirstPersonObject(renderContext, *identity, mainNull, localX, isOffhand, itemFlags, world);
        if (!isOffhand) return false;
        if (isWorkbench) {
            return handleFirstPersonOffhand(*this, renderContext, *player, offhand, FirstPersonHand::NativeOffhand, world);
        }
        if (identity->kind == pack::ItemKind::Gun) return true;
        if (identity->kind == pack::ItemKind::Attachment || identity->kind == pack::ItemKind::Ammo) {
            return handleFirstPersonOffhand(*this, renderContext, *player, offhand, FirstPersonHand::NativeOffhand, world);
        }
        return false;
    };
    if (inNativeFirstPersonRender) {
        try {
            if (interceptOffhand()) return;
        } catch (std::exception const& e) {
            logFirstPersonOffhandFailure(e.what());
        } catch (...) {
            logFirstPersonOffhandFailure("unknown render exception");
        }
    }
    origin(renderContext, renderObject, renderMetadata, itemFlags);
}

// Deliberately no global Mesh::_renderMesh hook: LL's by-value TextureList is an opaque
// empty static_vector placeholder, not an ABI-safe native container. Call-site counters
// above observe only our fully typed renderMesh(..., TextureVariant const&, ...) call.
LL_TYPE_INSTANCE_HOOK(
    FirstPersonGunHook,
    ll::memory::HookPriority::Normal,
    ItemInHandRenderer,
    &ItemInHandRenderer::renderFirstPerson,
    void,
    BaseActorRenderContext& context,
    Matrix const&           previousProjection,
    ItemContextFlags        flags
) {
    auto world = shooter::worldToken();
    bool mainHandGun = false;
    bool replacesMainHand = false;
    try {
        auto handBase=consumeHandTurn(context.mClientInstance,context.mScreenContext); // validate PRE-push, once
        mainHandGun = drawGun(*this, context, handBase);
        replacesMainHand = mainHandGun;
        if (!replacesMainHand && world && shooter::ownsClient(&context.mClientInstance)) {
            if (auto* player = context.mClientInstance.getLocalPlayer()) {
                auto const& selected = player->getSelectedItem();
                if (workbenchrender::isWorkbenchItem(selected)) {
                    replacesMainHand = workbenchrender::renderItem(
                        context, selected, workbenchrender::ItemPose::FirstPersonRight, true);
                } else {
                    auto identity = nbt::readItemIdentity(selected);
                    if (identity && identity->kind != pack::ItemKind::Gun) {
                        replacesMainHand = drawFirstPersonPackItem(*this, context, *player, *identity, FirstPersonHand::Main, world);
                    }
                }
            }
        }
    } catch (std::exception const& e) {
        logger().error("First-person gun render failed: {}", e.what());
    } catch (...) {
        logger().error("First-person gun render failed");
    }
    if (!replacesMainHand) {
        auto pose = anim::snapshot();
        // A gun draw may already have succeeded before a skin draw fails.
        if (!model::canUseGunRenderResources(world, pose.world, pose.gun.has_value())) {
            struct NativeFirstPersonScope {
                bool previous = std::exchange(inNativeFirstPersonRender, true);
                std::optional<glm::mat4> previousBase = std::exchange(nativeFirstPersonBase, std::nullopt);
                std::optional<glm::mat4> previousBaseInv = std::exchange(nativeFirstPersonBaseInv, std::nullopt);
                ~NativeFirstPersonScope() {
                    nativeFirstPersonBase = previousBase;
                    nativeFirstPersonBaseInv = previousBaseInv;
                    inNativeFirstPersonRender = previous;
                }
            } nativeFirstPersonScope;
            auto& stack = context.mScreenContext.camera.worldMatrixStack.get();
            if (!stack.stack->empty()) {
                nativeFirstPersonBase = stack.top()._m.get();
                nativeFirstPersonBaseInv = glm::inverse(*nativeFirstPersonBase);
            }
            return origin(context, previousProjection, flags);
        }
        return;
    }
    // Replacing the native first-person pass also bypasses its offhand draw.
    if (!mainHandGun && world && shooter::ownsClient(&context.mClientInstance)) {
        if (auto* player = context.mClientInstance.getLocalPlayer()) {
            handleFirstPersonOffhand(*this, context, *player, player->getOffhandSlot(), FirstPersonHand::Offhand, world);
        }
    }
}

// Native hand-pass bobView bobs the world matrix our gun draws on; Java TACZ cancels only this hand-pass bob.
LL_TYPE_INSTANCE_HOOK(
    HandViewBobHook,
    ll::memory::HookPriority::Normal,
    LevelRendererPlayer,
    &LevelRendererPlayer::bobView,
    void,
    Matrix& mv,
    float   alpha
) {
    auto session = shooter::worldToken();
    if (session) {
        auto hud = anim::hudState();
        if (model::canUseGunRenderResources(session, hud.world, hud.gun.has_value())) {
            // NOT the original TACZ implementation (Bedrock adaptation): Java TACZ keeps
            // vanilla's xBob/yBob hand lag and appends inverse -0.1 rotations. We render
            // from the pre-turn-sway hand matrix instead, then re-apply Java's net residual
            // C=Rx(a)*Ry(b)*Rx(-a)*Ry(-b) in base * projection correction * H * C * placement
            // order. Java's H precedes lag: ItemInHandRendererMixin.java:34-36,
            // GunItemRendererWrapper.java:144-156,185-206. Never apply the inverse rotations
            // alone to this already-unswayed matrix. The native parent is never overwritten.
            if (shooter::ownsClient(&mClientInstance) && hud.client==reinterpret_cast<uintptr_t>(&mClientInstance))
                captureHandTurn(mClientInstance,mv);
            return; // retain 0.4.1's hand-bob suppression, including put-away
        }
    }
    origin(mv, alpha);
}

bool hooked = false;
bool firstPersonObjectHookOk = false;
bool bobHooked = false;
bool thirdPersonHooked = false;
bool paperDollSlungHooked = false;
bool droppedItemHooked = false;
bool itemFrameHooked = false;

} // namespace

void enable() {
    enableCameraBones();
    enableSkinTextureSource(); // idempotent, including mod re-enable
    if (!thirdPersonHooked) thirdPersonHooked = ThirdPersonGunHook::hook() == 0;
    logger().info("[3p-gun] ItemInHandRenderer::renderItem hook={}", thirdPersonHooked);
    if (!paperDollSlungHooked) paperDollSlungHooked = PaperDollSlungGunHook::hook() == 0;
    logger().info("[3p-paperdoll-slung] DataDrivenRenderer::$render hook={}", paperDollSlungHooked);
    enableThirdPersonPose();
    if (!droppedItemHooked) droppedItemHooked = DroppedItemHook::hook() == 0;
    logger().info("[drop-render] ItemRenderer::$render hook={}", droppedItemHooked);
    if (!itemFrameHooked) itemFrameHooked = ItemFrameGunHook::hook() == 0;
    logger().info("[frame-render] BlockActorRenderDispatcher::render hook={}", itemFrameHooked);
    if (!firstPersonObjectHookOk) firstPersonObjectHookOk = FirstPersonObjectHook::hook() == 0;
    logger().info("[fp-offhand] ItemInHandRenderer::renderObject hook={}", firstPersonObjectHookOk);
    hooked = FirstPersonGunHook::hook() == 0;
    if (!hooked) logger().warn("Cannot hook first-person rendering; guns will look like their vanilla item");
    bobHooked = HandViewBobHook::hook() == 0;
    if (!bobHooked) logger().warn("Cannot hook hand view bobbing; guns will inherit vanilla view bobbing");
}

void disable() {
    workbenchrender::releaseWorld();
    disableCameraBones();
    disableThirdPersonPose();
    if (paperDollSlungHooked) PaperDollSlungGunHook::unhook();
    paperDollSlungHooked = false;
    if (thirdPersonHooked) ThirdPersonGunHook::unhook();
    thirdPersonHooked = false;
    if (droppedItemHooked) DroppedItemHook::unhook();
    droppedItemHooked = false;
    if (itemFrameHooked) ItemFrameGunHook::unhook();
    itemFrameHooked = false;
    disableSkinTextureSource();
    if (hooked) FirstPersonGunHook::unhook();
    hooked = false;
    if (firstPersonObjectHookOk) FirstPersonObjectHook::unhook();
    firstPersonObjectHookOk = false;
    if (bobHooked) HandViewBobHook::unhook();
    bobHooked = false;
    std::lock_guard lock(cacheMutex);
    releaseRuntimeParticles();
    if (muzzleLayerDiagnostic.reset()) logger().info("[muzzle-layer] both (mod disable)");
    scopePerformance.set(0);
    releaseResources("mod disable");
}

void releaseWorld(IClientInstance const* client) {
    workbenchrender::releaseWorld();
    std::lock_guard lock(cacheMutex);
    releaseRuntimeParticles(client);
    // endWorld validates the owning client before calling, even if no gun was drawn.
    if (muzzleLayerDiagnostic.reset()) logger().info("[muzzle-layer] both (world exit)");
    clearSkinTextureSource();
    scopePerformance.set(0);
    if (resourceKey && resourceKey->client == reinterpret_cast<uintptr_t>(client)) releaseResources("world exit");
}

void onPackReload() {
    std::lock_guard lock(cacheMutex);
    releaseRuntimeParticles();
    boundPackGeneration = 0;
    releaseResources("pack reload");
}

std::optional<model::muzzle::Offset> muzzleOffset() {
    auto pose=anim::snapshot();
    if (!pose.gun || pose.puttingAway || !anim::effectScopeCurrent(pose.world,pose.shellEpoch)) return {};
    std::lock_guard lock(cacheMutex);
    if (!resourceKey || boundPackGeneration!=TaczMod::getInstance().gunPacks().generation()) return {};
    return muzzleOffsetCache.getForTracer({pose.world,pose.shellEpoch,resourceSerial,pose.dimension},pose.frame,*pose.gun);
}

void diagnoseFrame() {
    static auto start = std::chrono::steady_clock::now();
    static uint64_t frames = 0;
    auto session = shooter::worldToken();
    if (!session) {
        start = std::chrono::steady_clock::now();
        frames = 0;
        return;
    }
    ++frames;
    auto now = std::chrono::steady_clock::now();
    auto seconds = std::chrono::duration<double>(now - start).count();
    if (seconds < 1) return;
    auto pose = anim::snapshot();
    if (model::canUseGunRenderResources(session, pose.world, pose.gun.has_value())) {
        auto* builder = renderDragonFrameBuilder();
        logger().info("[anim-frame] world={} frames={} seconds={:.2f} animFrame={} poseRev={} pipelinePresent={} rtx={} deferred={}",
            pose.world, frames, seconds, pose.frame, pose.revision,
            builder != nullptr, builder && builder->isRayTracingEnabled(), builder && builder->isDeferredEnabled());
    }
    start = now;
    frames = 0;
}

} // namespace tacz::client::render
