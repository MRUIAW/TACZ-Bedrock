#include "client/render/WorldPassProbe.h"

#include <chrono>
#include <exception>
#include <memory>
#include <mutex>
#include <optional>
#include <type_traits>
#include <variant>
#include <cmath>
#include <glm/gtc/matrix_transform.hpp>
#include "ll/api/command/CommandHandle.h"
#include "ll/api/command/CommandRegistrar.h"
#include "ll/api/event/EventBus.h"
#include "ll/api/event/command/ClientCommandRegisterEvent.h"
#include "ll/api/io/Logger.h"
#include "ll/api/memory/Hook.h"
#include "mc/client/game/IClientInstance.h"
#include "mc/client/gui/screens/ScreenContext.h"
#include "mc/client/player/LocalPlayer.h"
#include "mc/client/renderer/ActorShaderManager.h"
#include "mc/client/renderer/BaseActorRenderContext.h"
#include "mc/client/renderer/RenderMaterialGroup.h"
#include "mc/client/renderer/SupplementaryFieldAutoGenerationMode.h"
#include "mc/client/renderer/Tessellator.h"
#include "mc/client/renderer/TextureGroup.h"
#include "mc/client/renderer/blockactor/BlockActorRenderDispatcher.h"
#include "mc/client/renderer/blockactor/MovingBlockActorRenderer.h"
#include "mc/client/renderer/game/LevelRendererPlayer.h"
#include "mc/client/renderer/ptexture/LightTexture.h"
#include "mc/common/Globals.h"
#include "mc/deps/core/container/Blob.h"
#include "mc/deps/core/file/PathView.h"
#include "mc/deps/core/image/Image.h"
#include "mc/deps/core/image/ImageFormat.h"
#include "mc/deps/core/image/ImageUsage.h"
#include "mc/deps/core/math/AlphaUsage.h"
#include "mc/deps/core/math/Matrix.h"
#include "mc/deps/core/math/Vec2.h"
#include "mc/deps/core/math/Vec4.h"
#include "mc/deps/core/resource/ResourceFileSystem.h"
#include "mc/deps/core/resource/ResourceLocation.h"
#include "mc/deps/core/renderer/RenderMaterialInfo.h"
#include "mc/deps/core/string/HashedString.h"
#include "mc/deps/core_graphics/ImageBuffer.h"
#include "mc/deps/core_graphics/TextureSetLayerType.h"
#include "mc/deps/core_graphics/enums/PrimitiveMode.h"
#include "mc/deps/minecraft_renderer/framebuilder/FrameBuilder.h"
#include "mc/deps/minecraft_renderer/renderer/BedrockTexture.h"
#include "mc/deps/minecraft_renderer/renderer/MaterialPtr.h"
#include "mc/deps/minecraft_renderer/renderer/Mesh.h"
#include "mc/deps/minecraft_renderer/renderer/MeshData.h"
#include "mc/deps/minecraft_renderer/renderer/RenderMaterial.h"
#include "mc/deps/minecraft_renderer/renderer/TexturePtr.h"
#include "mc/deps/minecraft_renderer/resources/ClientTexture.h"
#include "mc/deps/minecraft_renderer/resources/OffscreenCaptureDescription.h"
#include "mc/deps/minecraft_renderer/resources/ServerTexture.h"
#include "mc/deps/renderer/Camera.h"
#include "mc/deps/renderer/MatrixStack.h"
#include "mc/world/level/block/BlockRenderLayer.h"
#include "mc/world/level/block/BrightnessPair.h"
#include "mc/world/level/block/actor/BlockActorRendererId.h"
#include "client/animation/GunAnimation.h"
#include "client/gameplay/ClientShooter.h"
#include "model/RenderResourceKey.h"
#include "model/WorldPassProbe.h"
#include "mod/TaczMod.h"

namespace tacz::client::render::worldprobe {
struct Params { int enabled; }; // external linkage for command reflection
namespace {
using Clock=std::chrono::steady_clock;
using Effects=void (LevelRendererPlayer::*)(BaseActorRenderContext&);
static_assert(std::is_same_v<decltype(&LevelRendererPlayer::renderEntityEffects),Effects>);
static_assert(std::is_same_v<decltype(&LevelRendererPlayer::$renderEntityEffects),Effects>);
// renderEntityEffects overrides the primary LevelRendererCamera base, not one of
// the secondary listener bases. No secondary-base this adjustment is needed.
using Texture=std::variant<std::monostate,mce::TexturePtr,mce::ClientTexture,mce::ServerTexture>;
using Draw=void (mce::Mesh::*)(mce::MeshContext&,mce::MaterialPtr const&,Texture const&,
    uint,uint,OffscreenCaptureDescription const&,mce::IndexBufferContainer const*) const;
static_assert(std::is_same_v<decltype(static_cast<Draw>(&mce::Mesh::renderMesh)),Draw>);
static_assert(std::is_same_v<decltype(&Tessellator::vertex),void (Tessellator::*)(float,float,float)>);
static_assert(std::is_same_v<decltype(&MatrixStack::push),MatrixStack::MatrixStackRef (MatrixStack::*)(bool)>);
using Upload=BedrockTexture& (mce::TextureGroup::*)(ResourceLocation const&,cg::ImageBuffer);
static_assert(std::is_same_v<decltype(static_cast<Upload>(&mce::TextureGroup::uploadTexture)),Upload>);
using End=mce::Mesh (Tessellator::*)(Tessellator::UploadMode,std::string_view,SupplementaryFieldAutoGenerationMode);
static_assert(std::is_same_v<decltype(&Tessellator::end),End>);
static_assert(std::is_same_v<decltype((std::declval<ScreenContext&>().isDrawingMovingBlock)),bool&>);
static_assert(std::is_same_v<decltype((std::declval<ScreenContext&>().isAlphaMaskedTintEnabled)),bool&>);

auto& log() { return TaczMod::getInstance().getSelf().getLogger(); }
std::mutex mutex;
bool hooked=false;
ll::event::ListenerPtr commandListener;
struct State {
    uint64_t world=0, serial=0, packGeneration=0;
    bool draw=false, resolutionLogged=false, failed=false, rebuild=false;
    unsigned reports=0;
    model::worldprobe::Counter counts;
    Clock::time_point at=Clock::now();
    std::optional<model::RenderResourceKey> key;
    std::optional<mce::Mesh> mesh;
    std::optional<mce::Mesh> singleblockMesh;
    Texture texture;
    std::unique_ptr<ResourceLocation> location;
    std::weak_ptr<mce::TextureGroup> owner;
    std::array<std::optional<mce::MaterialPtr>,3> materials;
    std::array<bool,3> quadLogged{};
    bool incompleteLogged=false,singleblockFailed=false;
    bool lightUVSupplied=false,pbrSupplied=false,tangentSupplied=false;
    size_t retainedTangents=0;
    std::array<uint64_t,3> perQuadDraws{};
    uint64_t draws=0, errors=0, drawFrame=0, duplicateDraws=0;
    std::array<uintptr_t,8> drawnCameras{}; // bounded; raw callback counts are never deduplicated
    size_t drawnCameraCount=0;
};
// Like GunRenderer, no GPU destructors after renderer shutdown. Explicit lifecycle
// release runs while the owning world/resources are still valid.
auto& state=*new State;
void release() {
    state.mesh.reset(); state.singleblockMesh.reset(); state.texture={};
    if (auto owner=state.owner.lock(); owner && state.location) owner->unloadTexture(*state.location,false);
    state.location.reset(); state.owner.reset(); state.materials={}; state.key.reset(); state.failed=false;
    state.singleblockFailed=false; state.lightUVSupplied=state.pbrSupplied=state.tangentSupplied=false;
    state.retainedTangents=0;
}
void begin(uint64_t world) {
    if (state.world==world) return;
    release(); std::destroy_at(&state); std::construct_at(&state); state.world=world;
}
char const* backend(int value) { return value==1 ? "RTX" : value==2 ? "deferred" : "normal"; }
int lighting() {
    auto* builder=renderDragonFrameBuilder();
    return builder && builder->isRayTracingEnabled() ? 1 : builder && builder->isDeferredEnabled() ? 2 : 0;
}
mce::RenderMaterial* native(int layer) {
    auto const& material=state.materials[layer];
    auto* info=material ? material->mRenderMaterialInfoPtr.get() : nullptr;
    return info ? info->mPtr.get() : nullptr;
}
void incomplete(std::string const& what) {
    if (!state.incompleteLogged) {
        log().warn("[world-pass-probe] singleblock incomplete: {} world={} (controls remain enabled; no substitution)",what,state.world);
        state.incompleteLogged=true;
    }
}
void prepareSingleBlock(ScreenContext& screen) {
    // A separate mesh leaves the original left/right controls byte-for-byte as in
    // 059ac6d. Same texture and geometry, but enable the native block vertex fields.
    Tessellator batch(screen.tessellator.mBufferResourceService);
    batch.begin({},mce::PrimitiveMode::QuadList,4,false);
    batch.color(1.f,1.f,1.f,1.f);
    constexpr std::array<glm::vec2,4> positions={glm::vec2{-.5f,-.5f},{.5f,-.5f},{.5f,.5f},{-.5f,.5f}};
    constexpr std::array<glm::vec2,4> uv={glm::vec2{0,1},{1,1},{1,0},{0,0}};
    for (size_t i=0;i<4;++i) {
        batch.mNextUV[0]=uv[i]; batch.mNextNormal=glm::vec4{0,0,1,0};
        batch.mNextUV[1]=model::worldprobe::singleBlockLightUV;
        batch.mNextPBRTextureIdx=model::worldprobe::NoPbrTexture;
        batch.vertex(positions[i].x,positions[i].y,0.f);
    }
    auto const& data=batch.mMeshData.get();
    state.lightUVSupplied=data.mTextureUVs[1]->size()==4;
    state.pbrSupplied=data.mPBRTextureIndices->size()==4;
    if (state.lightUVSupplied) for (auto const& uv1:data.mTextureUVs[1].get())
        state.lightUVSupplied=state.lightUVSupplied && uv1==model::worldprobe::singleBlockLightUV;
    if (state.pbrSupplied) for (auto index:data.mPBRTextureIndices.get())
        state.pbrSupplied=state.pbrSupplied && index==model::worldprobe::NoPbrTexture;
    // Use native generation, not a guessed VertexLayout / field-enable bit index.
    state.singleblockMesh.emplace(batch.end(Tessellator::UploadMode::Buffered,
        "tacz temporary singleblock probe",SupplementaryFieldAutoGenerationMode::NormalsAndTangents));
    auto const& tangents=state.singleblockMesh->mMeshData->mTangents.get();
    state.retainedTangents=tangents.size();
    state.tangentSupplied=tangents.size()==4;
    if (state.tangentSupplied) for (auto tangent:tangents) {
        state.tangentSupplied=state.tangentSupplied && std::isfinite(tangent.x) && std::isfinite(tangent.y)
            && std::isfinite(tangent.z) && std::isfinite(tangent.w) && glm::length(glm::vec3(tangent))>.5f
            && std::abs(tangent.w)>.5f;
    }
    std::string missing;
    if (!state.lightUVSupplied) missing+="TEXCOORD1 missing/mismatched; ";
    if (!state.pbrSupplied) missing+="TEXCOORD4 PBR sentinel missing/mismatched; ";
    if (!state.tangentSupplied) missing+="TANGENT generation not verifiable in retained MeshData; ";
    if (!state.singleblockMesh->isValid()) { missing+="invalid SingleBlock mesh; "; state.singleblockFailed=true; }
    if (!missing.empty()) incomplete(missing);
}
void logQuad(int layer,bool moving,bool masked) {
    if (state.quadLogged[layer]) return;
    state.quadLogged[layer]=true;
    auto* material=native(layer);
    log().info("[world-pass-probe] world={} backend={} quad={} material={} resolved={} movingBlockFlag={} alphaMaskedTint={} inputs=POSITION,COLOR,NORMAL,TEXCOORD0 tangentGeneration={} tangentVerified={} retainedTangents={} TEXCOORD1={} TEXCOORD4={} fullBrightSkyBlock=15/15 pbrIndex={} lightUV1=({:.9g},{:.9g})",
        state.world,backend(state.key->lighting),layer==0 ? "left" : layer==1 ? "right" : "third",
        material ? material->mFullMaterialName.get() : "missing",material!=nullptr,moving,masked,
        layer==2 ? "native-NormalsAndTangents" : "none",layer==2 && state.tangentSupplied,
        layer==2 ? state.retainedTangents : 0,layer==2 && state.lightUVSupplied,layer==2 && state.pbrSupplied,
        layer==2 ? int(model::worldprobe::NoPbrTexture) : -1,
        layer==2 ? model::worldprobe::singleBlockLightUV.x : 0.f,
        layer==2 ? model::worldprobe::singleBlockLightUV.y : 0.f);
}
void prepare(BaseActorRenderContext& context) {
    auto& client=context.mClientInstance;
    auto& screen=context.mScreenContext;
    auto textures=client.getTextureGroup();
    auto buffers=screen.tessellator.mBufferResourceService.lock();
    auto* builder=renderDragonFrameBuilder();
    model::RenderResourceKey key{state.world,reinterpret_cast<uintptr_t>(&client),
        reinterpret_cast<uintptr_t>(textures.get()),reinterpret_cast<uintptr_t>(buffers.get()),
        reinterpret_cast<uintptr_t>(builder),lighting()};
    if (!key.ready()) { release(); return; }
    auto generation=TaczMod::getInstance().gunPacks().generation();
    if (!state.rebuild && state.key && *state.key==key && state.packGeneration==generation) return;
    release(); state.key=key; ++state.serial;
    state.rebuild=false;
    state.packGeneration=generation;
    // Try both exact requested materials; no opaque/cutout fallback or shared edits.
    auto& renderers=client.getBlockEntityRenderDispatcher().mRenderers.get();
    auto* moving=static_cast<MovingBlockActorRenderer*>(renderers[BlockActorRendererId::MovingBlock].get());
    if (moving) {
        state.materials[0].emplace(moving->mBlockMaterials[static_cast<int>(BlockRenderLayer::RenderlayerBlend)].get());
        state.materials[2].emplace(moving->mBlockMaterials[static_cast<int>(BlockRenderLayer::RenderlayerBlend)].get());
    }
    state.materials[1].emplace(mce::RenderMaterialGroup::switchable(),HashedString{"entity_alphablend"});
    if (!state.resolutionLogged) {
        for (int layer=0;layer<2;++layer) {
            auto* material=native(layer);
            log().info("[world-pass-probe] world={} backend={} quad={} requested={} resolved={} native={} blend={} src={} dst={}",
                state.world,backend(key.lighting),layer==0 ? "left" : "right",
                layer==0 ? "MovingBlock:RenderlayerBlend" : "switchable:entity_alphablend",material!=nullptr,
                material ? material->mFullMaterialName.get() : "missing",
                material ? int(material->blendStateDescription->enableBlend) : -1,
                material ? int(material->blendStateDescription->blendSource) : -1,
                material ? int(material->blendStateDescription->blendDestination) : -1);
        }
        state.resolutionLogged=true;
    }
    auto pixels=model::worldprobe::gradient();
    mce::Image image(64,1,mce::ImageFormat::RGBA8Unorm,mce::ImageUsage::SRGB);
    image.mAlphaUsage=mce::AlphaUsage::Transparent;
    image.setRawImage(mce::Blob(pixels.data(),pixels.size()));
    auto name="tacz/runtime/world-pass-probe/"+std::to_string(state.world)+"/"+std::to_string(state.serial);
    state.location=std::make_unique<ResourceLocation>(Core::PathView(name),ResourceFileSystem::Raw);
    state.owner=textures;
    auto& uploaded=textures->uploadTexture(*state.location,cg::ImageBuffer(std::move(image)));
    state.texture=mce::TexturePtr(uploaded,*state.location,cg::TextureSetLayerType::Color);
    Tessellator batch(screen.tessellator.mBufferResourceService);
    batch.begin({},mce::PrimitiveMode::QuadList,4,false);
    batch.color(1.f,1.f,1.f,1.f);
    constexpr std::array<glm::vec2,4> positions={glm::vec2{-.5f,-.5f},{.5f,-.5f},{.5f,.5f},{-.5f,.5f}};
    constexpr std::array<glm::vec2,4> uv={glm::vec2{0,1},{1,1},{1,0},{0,0}};
    for (size_t i=0;i<4;++i) {
        batch.mNextUV[0]=uv[i]; batch.mNextNormal=glm::vec4{0,0,1,0};
        batch.vertex(positions[i].x,positions[i].y,0.f);
    }
    state.mesh.emplace(batch.end(Tessellator::UploadMode::Buffered,"tacz temporary world probe",SupplementaryFieldAutoGenerationMode{}));
    if (!state.mesh->isValid()) state.failed=true;
    try { prepareSingleBlock(screen); }
    catch (std::exception const& error) { state.singleblockFailed=true; incomplete(std::string("mesh preparation: ")+error.what()); }
    catch (...) { state.singleblockFailed=true; incomplete("mesh preparation threw; unavailable inputs not substituted"); }
    if (!native(2)) incomplete("moving-block RenderlayerBlend material unresolved");
}
void pop(MatrixStack::MatrixStackRef& ref) {
    ref.stack->_isDirty=true;
    if (ref.stack->sortOrigin->has_value() && (ref.stack->stack->size()-1)<=ref.stack->sortOrigin->value())
        ref.stack->sortOrigin->reset();
    ref.stack->stack->pop_back(); ref.mat=nullptr; ref.stack=nullptr;
}
void draw(BaseActorRenderContext& context) {
    prepare(context);
    if (!state.key || state.failed || !state.mesh || !state.mesh->isValid()) return;
    auto& client=context.mClientInstance;
    auto* player=client.getLocalPlayer();
    auto* light=client.getLightTexture();
    auto& screen=context.mScreenContext;
    auto& stack=screen.camera.worldMatrixStack.get();
    if (!player || !light || stack.stack->empty()) return;
    auto frame=state.counts.frame;
    if (state.drawFrame!=frame) {
        state.drawFrame=frame; state.drawnCameraCount=0;
    }
    auto identity=reinterpret_cast<uintptr_t>(&screen.camera);
    auto end=state.drawnCameras.begin()+state.drawnCameraCount;
    if (std::find(state.drawnCameras.begin(),end,identity)!=end || state.drawnCameraCount==state.drawnCameras.size()) {
        ++state.duplicateDraws; return; // do not accidentally stack alpha on repeated callbacks
    }
    state.drawnCameras[state.drawnCameraCount++]=identity;
    auto eye=player->getEyePos(); auto look=player->getViewVector();
    glm::vec3 e{eye.x,eye.y,eye.z}, f{look.x,look.y,look.z};
    // Camera-relative coordinates, matching the world effects' camera origin, not
    // first-person projection compensation. Native view/projection stay untouched.
    if (!context.mImpl) return;
    auto camera=context.mImpl->mCameraPosition.get();
    auto base=stack.top()._m.get();
    BrightnessPair full; full.sky->mValue=15; full.block->mValue=15;
    for (int layer=0;layer<3;++layer) {
        if (layer==2 && (state.singleblockFailed || !state.singleblockMesh)) {
            logQuad(layer,screen.isDrawingMovingBlock,screen.isAlphaMaskedTintEnabled);
            continue;
        }
        if (!native(layer)) logQuad(layer,screen.isDrawingMovingBlock,screen.isAlphaMaskedTintEnabled);
        if (!native(layer)) continue;
        auto vertices=model::worldprobe::quad(e,f,layer);
        glm::mat4 transform{1};
        transform[0]=glm::vec4{vertices[1]-vertices[0],0};
        transform[1]=glm::vec4{vertices[3]-vertices[0],0};
        transform[2]=glm::vec4{glm::cross(glm::vec3(transform[0]),glm::vec3(transform[1])),0};
        transform[3]=glm::vec4{(vertices[0]+vertices[2])*.5f-glm::vec3{camera.x,camera.y,camera.z},1};
        ActorShaderManager::setupShaderParameters(screen,player->getDimensionBlockSource(),full,
            glm::vec4{1,1,1,1},1.f,true,*light,Vec2{1,1},Vec4{0,0,0,0});
        auto matrix=stack.push(false); matrix.stack->_isDirty=true;
        matrix.mat->_m=base*transform;
        try {
            if (layer==2) {
                // The native submitter translates this typed tint flag into
                // AlphaMaskedTint.x=0. No raw uniform offset/shared-material edit.
                // Scope is exactly one submission; restoration precedes any catch.
                model::worldprobe::SingleBlockScope scope(screen.isDrawingMovingBlock,screen.isAlphaMaskedTintEnabled);
                logQuad(layer,screen.isDrawingMovingBlock,screen.isAlphaMaskedTintEnabled);
                state.singleblockMesh->renderMesh(screen,*state.materials[layer],state.texture,0,4,OffscreenCaptureDescription{},nullptr);
            } else {
                logQuad(layer,screen.isDrawingMovingBlock,screen.isAlphaMaskedTintEnabled);
                state.mesh->renderMesh(screen,*state.materials[layer],state.texture,0,4,OffscreenCaptureDescription{},nullptr);
            }
            ++state.draws;
            ++state.perQuadDraws[layer];
        } catch (...) {
            pop(matrix);
            if (layer==2) { state.singleblockFailed=true; incomplete("third mesh submission threw; flags restored; left/right unaffected"); continue; }
            throw;
        }
        pop(matrix);
    }
}
LL_TYPE_INSTANCE_HOOK(EffectsProbe,ll::memory::HookPriority::Normal,LevelRendererPlayer,
    &LevelRendererPlayer::$renderEntityEffects,void,BaseActorRenderContext& context) {
    origin(context); // always first, unchanged, including menus and disabled probe
    auto world=shooter::worldToken();
    if (!world || !shooter::ownsClient(&context.mClientInstance)) return;
    std::lock_guard lock(mutex);
    begin(world);
    state.counts.effect(anim::snapshot().frame);
    if (!state.draw) return;
    try { draw(context); }
    catch (std::exception const& error) {
        if (state.errors++==0) log().error("[world-pass-probe] draw failed: {}; disabled until resource change/toggle",error.what());
        state.failed=true;
    } catch (...) {
        if (state.errors++==0) log().error("[world-pass-probe] draw failed; disabled until resource change/toggle");
        state.failed=true;
    }
}
} // namespace
void enable() {
    hooked=EffectsProbe::hook()==0;
    log().info("[world-pass-probe] typed effects hook={} defaultDraw=0 maxReports=120; view flags unavailable (no ViewRenderData argument)",hooked);
    commandListener=ll::event::EventBus::getInstance().emplaceListener<ll::event::ClientCommandRegisterEvent>([](auto&) {
        auto& command=ll::command::CommandRegistrar::getClientInstance().getOrCreateCommand("taczprobe","TEMPORARY world-pass live probe");
        command.overload<Params>().text("world").required("enabled").execute([](CommandOrigin const&,CommandOutput& output,Params const& params) {
            if (params.enabled!=0 && params.enabled!=1) return output.error("world: 0|1");
            auto world=shooter::worldToken();
            if (!world) return output.error("No world session");
            std::lock_guard lock(mutex); begin(world);
            if (!hooked) return output.error("World effects hook unavailable");
            state.draw=params.enabled!=0; state.reports=0; state.at=Clock::now();
            state.rebuild=true; state.errors=0;
            output.success(state.draw ? "World probe ON: left=block blend; middle=entity blend; third=SingleBlock flag+inputs; alpha 0->1; logs 120 seconds" : "World probe OFF (memory only)");
        });
    });
}
void disable() {
    if (commandListener) ll::event::EventBus::getInstance().removeListener(commandListener);
    commandListener=nullptr;
    if (hooked) EffectsProbe::unhook();
    hooked=false;
    std::lock_guard lock(mutex); release(); std::destroy_at(&state); std::construct_at(&state);
}
void releaseWorld(IClientInstance const*) {
    std::lock_guard lock(mutex); release(); std::destroy_at(&state); std::construct_at(&state);
}
void firstPerson(BaseActorRenderContext& context) {
    auto world=shooter::worldToken();
    if (!world || !shooter::ownsClient(&context.mClientInstance)) return;
    std::lock_guard lock(mutex); begin(world); state.counts.gun(anim::snapshot().frame);
}
void frame() {
    auto world=shooter::worldToken();
    if (!world) return;
    std::lock_guard lock(mutex); begin(world);
    state.counts.advance(anim::snapshot().frame);
    auto now=Clock::now();
    double elapsed=std::chrono::duration<double>(now-state.at).count();
    if (elapsed<1) return;
    auto window=state.counts.take();
    if (state.reports<120) {
        auto* builder=renderDragonFrameBuilder();
        log().info("[world-pass-probe] world={} frame={} seconds={:.2f} backend={} pipeline={} draw={} frames={} calls={} callsPerFrame=min:{}/max:{}/mean:{:.3f} zeroCallFrames={} firstPersonFrames={} sameFrameBoth={} viewFlagsReadable=false shadow=unavailable drawEntityEffects=unavailable quadsSubmitted={} quadDraws={}/{}/{} singleblockFailed={} duplicateDrawsSkipped={} errors={} report={}/120",
            world,state.counts.frame,elapsed,backend(lighting()),builder!=nullptr,state.draw,window.frames,window.calls,
            window.frames ? window.minimum : 0,window.maximum,window.mean(),window.missingFrames,
            window.firstPersonFrames,window.sharedFrames,state.draws,state.perQuadDraws[0],state.perQuadDraws[1],state.perQuadDraws[2],
            state.singleblockFailed,state.duplicateDraws,state.errors,++state.reports);
    }
    state.draws=0; state.perQuadDraws={}; state.duplicateDraws=0; state.at=now;
}
} // namespace tacz::client::render::worldprobe
