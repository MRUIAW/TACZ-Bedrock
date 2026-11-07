#include "client/render/BulletHoles.h"
#include "client/render/WorldFovDiagnostics.h"
#include "client/render/AmmoEffects.h"
#include "client/render/ParticleProbe.h"
#include "client/render/CampfireTrail.h"
#include "client/render/ParticleTickObserver.h"

#include <chrono>
#include <fstream>
#include <memory>
#include <mutex>
#include <random>
#include <type_traits>
#include <variant>
#include <glm/gtc/matrix_transform.hpp>
#include "ll/api/command/CommandHandle.h"
#include "ll/api/command/CommandRegistrar.h"
#include "ll/api/event/EventBus.h"
#include "ll/api/event/command/ClientCommandRegisterEvent.h"
#include "ll/api/memory/Hook.h"
#include "ll/api/service/TargetedBedrock.h"
#include "mc/client/game/ClientInstance.h"
#include "mc/client/gui/screens/ScreenContext.h"
#include "mc/client/player/LocalPlayer.h"
#include "mc/client/renderer/ActorShaderManager.h"
#include "mc/client/renderer/BaseActorRenderContext.h"
#include "mc/client/renderer/SupplementaryFieldAutoGenerationMode.h"
#include "mc/client/renderer/Tessellator.h"
#include "mc/client/renderer/TextureGroup.h"
#include "mc/client/renderer/blockactor/BlockActorRenderDispatcher.h"
#include "mc/client/renderer/blockactor/MovingBlockActorRenderer.h"
#include "mc/client/renderer/game/LevelRendererPlayer.h"
#include "mc/client/renderer/ptexture/LightTexture.h"
#include "mc/client/renderer/texture/TextureUVCoordinateSet.h"
#include "mc/common/Globals.h"
#include "mc/deps/core/math/Matrix.h"
#include "mc/deps/core/math/Vec2.h"
#include "mc/deps/core/math/Vec4.h"
#include "mc/deps/core_graphics/enums/PrimitiveMode.h"
#include "mc/deps/minecraft_renderer/framebuilder/FrameBuilder.h"
#include "mc/deps/minecraft_renderer/renderer/Mesh.h"
#include "mc/deps/minecraft_renderer/renderer/MeshData.h"
#include "mc/deps/minecraft_renderer/renderer/BedrockTextureData.h"
#include "mc/deps/minecraft_renderer/renderer/TexturePtr.h"
#include "mc/deps/minecraft_renderer/resources/ClientTexture.h"
#include "mc/deps/minecraft_renderer/resources/ServerTexture.h"
#include "mc/deps/renderer/Camera.h"
#include "mc/deps/renderer/MatrixStack.h"
#include "mc/world/level/block/BlockRenderLayer.h"
#include "mc/world/level/Level.h"
#include "mc/world/level/block/BrightnessPair.h"
#include "mc/world/level/block/actor/BlockActorRendererId.h"
#include "client/gameplay/ClientShooter.h"
#include "model/RenderResourceKey.h"
#include "native/BulletHole.h"
#include "net/BulletHolePacket.h"
#include "pack/HoleAssets.h"
#include "mod/TaczMod.h"

namespace tacz::client::holes {
struct DiagnosticParams { int count; };
namespace {
namespace h=model::hole;
using Clock=std::chrono::steady_clock;
using Effects=void (LevelRendererPlayer::*)(BaseActorRenderContext&);
static_assert(std::is_same_v<decltype(&LevelRendererPlayer::renderEntityEffects),Effects>);
static_assert(std::is_same_v<decltype(&LevelRendererPlayer::$renderEntityEffects),Effects>);
using Packs=void (ClientInstance::*)(Bedrock::NotNullNonOwnerPtr<ActorResourceDefinitionGroup> const&);
static_assert(std::is_same_v<decltype(&ClientInstance::onActiveResourcePacksChanged),Packs>);
static_assert(std::is_same_v<decltype(&ClientInstance::$onActiveResourcePacksChanged),Packs>);
using Texture=std::variant<std::monostate,mce::TexturePtr,mce::ClientTexture,mce::ServerTexture>;
using Draw=void (mce::Mesh::*)(mce::MeshContext&,mce::MaterialPtr const&,Texture const&,uint,uint,
    OffscreenCaptureDescription const&,mce::IndexBufferContainer const*) const;
static_assert(std::is_same_v<decltype(static_cast<Draw>(&mce::Mesh::renderMesh)),Draw>);
using End=mce::Mesh (Tessellator::*)(Tessellator::UploadMode,std::string_view,SupplementaryFieldAutoGenerationMode);
static_assert(std::is_same_v<decltype(&Tessellator::end),End>);
static_assert(static_cast<unsigned>(SupplementaryFieldAutoGenerationMode::NormalsAndTangents)==1);
static_assert(static_cast<unsigned>(SupplementaryFieldAutoGenerationMode::UVBias)==2);
// Native end() tests these independently as bits, normals/tangents BEFORE UVBias.
constexpr auto HoleFields=static_cast<SupplementaryFieldAutoGenerationMode>(
    static_cast<unsigned>(SupplementaryFieldAutoGenerationMode::NormalsAndTangents)
    |static_cast<unsigned>(SupplementaryFieldAutoGenerationMode::UVBias));
using ParticleSprite=TextureUVCoordinateSet (*)(IRandom&,Block const&);
static_assert(std::is_same_v<decltype(&LevelRendererPlayer::getDestructionParticlesTexture),ParticleSprite>);
static_assert(std::is_same_v<decltype((std::declval<ScreenContext&>().isDrawingMovingBlock)),bool&>);
static_assert(std::is_same_v<decltype((std::declval<ScreenContext&>().isAlphaMaskedTintEnabled)),bool&>);
auto& log() { return TaczMod::getInstance().getSelf().getLogger(); }
struct Hole {
    h::Message message;
    int64_t age=0,life=0;
    unsigned u=0,v=0;
    glm::vec3 tracer{1};
    glm::vec4 uv{};
    bool prepared=false,diagnostic=false,drawLogged=false;
    std::optional<mce::Mesh> mesh;
    int meshLight=-1;
    float meshAlpha=-1;
};
struct Pending { uint64_t world,epoch; h::Message message; };
struct State {
    h::Pool<std::unique_ptr<Hole>> pool;
    std::deque<Pending> inbox;
    uint64_t epoch=1,packGeneration=0;
    std::optional<model::RenderResourceKey> resources;
    unsigned diagnostic=0;
    Clock::time_point deadline;
    Clock::time_point rearmAfter;
    bool enabled=false,failed=false;
    int configLife=400;
    double configFade=.98;
};
// Explicit pre-teardown release, never GPU destruction at process shutdown.
auto& state=*new State;
std::mutex mutex;
std::mt19937 random{std::random_device{}()};
ll::event::ListenerPtr command;
bool effectsHook=false,packsHook=false;
void removed(Hole const& hole,char const* reason) {
    if (hole.diagnostic) log().info("[hole-client] remove block=({},{},{}) age={} life={} reason={}",
        hole.message.block.x,hole.message.block.y,hole.message.block.z,hole.age,hole.life,reason);
}
void clearLocked(char const* reason) {
    for (auto const& hole:state.pool.values) removed(*hole,reason);
    state.pool.values.clear(); state.pool.scope={}; state.inbox.clear();
    state.resources.reset(); ++state.epoch; state.failed=false;
    state.diagnostic=0;
}
class Handler final:public ll::network::PacketHandlerBase<Handler,net::BulletHolePacket> {
public:
    void handlePacket(NetworkIdentifier const&,NetEventCallback&,ll::network::PacketSide,net::BulletHolePacket const& p) const {
        auto world=shooter::worldToken(); if (!world || !p.message) return;
        std::lock_guard lock(mutex);
        if (!state.enabled || world!=shooter::worldToken()) return;
        if (state.inbox.size()==h::Capacity) state.inbox.pop_front();
        state.inbox.push_back({world,state.epoch,*p.message}); // pure data only on network thread
    }
};
void sync(uint64_t world,int dimension) {
    auto const& scope=state.pool.scope;
    if (scope.world==world && scope.dimension==dimension) return;
    // First live scope retains its generation-stamped incoming packets. A transfer
    // drops old packets, including a previous visit to the same dimension.
    if (scope.world) clearLocked("world/dimension");
    state.pool.sync({world,state.epoch,dimension});
}
void receive(LocalPlayer& player) {
    auto world=shooter::worldToken(); int dimension=player.getDimensionId();
    sync(world,dimension);
    auto& region=player.getDimensionBlockSource();
    while (!state.inbox.empty()) {
        auto p=std::move(state.inbox.front()); state.inbox.pop_front();
        if (p.world!=world || p.epoch!=state.epoch || p.message.dimension!=dimension) continue;
        auto hole=std::make_unique<Hole>(); hole->message=std::move(p.message);
        hole->diagnostic=state.diagnostic && Clock::now()<state.deadline;
        if (hole->diagnostic) --state.diagnostic;
        std::uniform_int_distribution<unsigned> offset(0,15);
        hole->u=offset(random); hole->v=offset(random);
        if (state.configLife<=1) hole->life=state.configLife;
        else {
            std::uniform_int_distribution<uint32_t> life(0,uint32_t(state.configLife/2-1));
            hole->life=h::lifetime(state.configLife,life(random));
        }
        hole->tracer=pack::holeTracer(TaczMod::getInstance().gunPacks(),hole->message);
        if (hole->diagnostic) log().info("[hole-client] received block=({},{},{}) face={} life={} offsets={}/{} tint=({:.4f},{:.4f},{:.4f})",
            hole->message.block.x,hole->message.block.y,hole->message.block.z,hole->message.face,hole->life,
            hole->u,hole->v,hole->tracer.x,hole->tracer.y,hole->tracer.z);
        auto const& block=region.getBlock(BlockPos{hole->message.block.x,hole->message.block.y,hole->message.block.z});
        auto why=native::holeAttachment(region,hole->message);
        if (native::holeTarget(block) || why!=h::Removal::Keep || !hole->life) {
            removed(*hole,native::holeTarget(block) ? "target" : !hole->life ? "lifetime" : h::reason(why)); continue;
        }
        if (state.pool.values.size()==h::Capacity) removed(*state.pool.values.front(),"cap-oldest");
        state.pool.push(std::move(hole));
    }
}
void configure() {
    try {
        auto path=TaczMod::getInstance().getSelf().getModDir()/"config"/"render.json";
        nlohmann::json config=nlohmann::json::object();
        if (std::ifstream input{path};input) config=nlohmann::json::parse(input);
        auto life=config.value("bullet_hole_particle_life",int64_t(400));
        auto fade=config.value("bullet_hole_particle_fade_threshold",.98);
        if (life<0 || life>INT32_MAX || !std::isfinite(fade) || fade<0 || fade>1)
            throw std::runtime_error("bullet-hole config outside Java ranges");
        state.configLife=int(life); state.configFade=fade;
        config["bullet_hole_particle_life"]=life; config["bullet_hole_particle_fade_threshold"]=fade;
        std::filesystem::create_directories(path.parent_path());
        std::ofstream out{path}; out<<config.dump(2)<<'\n';
    } catch (std::exception const& e) {
        state.configLife=400; state.configFade=.98;
        log().warn("[hole-client] config unavailable: {}; using Java defaults",e.what());
    }
}
void build(ScreenContext& screen,Hole& hole) {
    auto alpha=h::alpha(hole.age,hole.life,state.configFade);
    auto light=h::light(hole.age);
    if (hole.mesh && hole.meshLight==light && hole.meshAlpha==alpha) return;
    hole.mesh.reset();
    auto vertices=h::vertices(hole.message.face);
    auto colour=h::tint(hole.tracer,hole.age);
    auto uv=hole.uv;
    std::array<glm::vec2,4> tex={glm::vec2{uv.z,uv.w},{uv.z,uv.y},{uv.x,uv.y},{uv.x,uv.w}};
    Tessellator batch(screen.tessellator.mBufferResourceService);
    batch.begin({},mce::PrimitiveMode::QuadList,4,false);
    batch.color(colour.r,colour.g,colour.b,alpha);
    for (size_t i=0;i<4;++i) {
        batch.mNextUV[0]=tex[i]; // native end(UVBias) packs once, with per-quad edge flags
        batch.mNextUV[1]=h::lightUV(hole.age);
        batch.mNextNormal=glm::vec4(h::normals[hole.message.face],0);
        batch.mNextPBRTextureIdx=h::NoPbr;
        // Keep geometry near origin: native half-position packing must not swallow
        // the .0005 lift at large world coordinates. Translate only in the matrix.
        batch.vertex(vertices[i].x,vertices[i].y,vertices[i].z);
    }
    hole.mesh.emplace(batch.end(Tessellator::UploadMode::Buffered,"tacz bullet hole",
        HoleFields));
    if (!hole.mesh->isValid() || hole.mesh->mMeshData->mTangents->size()!=4)
        throw std::runtime_error("SingleBlock hole mesh/tangent generation incomplete");
    hole.meshLight=light; hole.meshAlpha=alpha;
}
struct MatrixScope {
    MatrixStack::MatrixStackRef ref;
    explicit MatrixScope(MatrixStack& stack):ref(stack.push(false)) { ref.stack->_isDirty=true; }
    ~MatrixScope() {
        ref.stack->_isDirty=true;
        if (ref.stack->sortOrigin->has_value() && ref.stack->stack->size()-1<=ref.stack->sortOrigin->value())
            ref.stack->sortOrigin->reset();
        ref.stack->stack->pop_back(); ref.mat=nullptr; ref.stack=nullptr;
    }
};
void draw(BaseActorRenderContext& context) {
    auto& client=context.mClientInstance; auto* player=client.getLocalPlayer();
    if (!player) return;
    sync(shooter::worldToken(),player->getDimensionId());
    auto& screen=context.mScreenContext;
    auto textures=client.getTextureGroup(); auto buffers=screen.tessellator.mBufferResourceService.lock();
    auto* builder=renderDragonFrameBuilder();
    int lighting=builder && builder->isRayTracingEnabled() ? 1 : builder && builder->isDeferredEnabled() ? 2 : 0;
    model::RenderResourceKey key{shooter::worldToken(),reinterpret_cast<uintptr_t>(&client),
        reinterpret_cast<uintptr_t>(textures.get()),reinterpret_cast<uintptr_t>(buffers.get()),
        reinterpret_cast<uintptr_t>(builder),lighting};
    if (!key.ready()) return;
    auto generation=TaczMod::getInstance().gunPacks().generation();
    if ((state.resources && *state.resources!=key) || (state.packGeneration && state.packGeneration!=generation)) {
        clearLocked("render resources/pack reload"); sync(shooter::worldToken(),player->getDimensionId());
    }
    state.resources=key; state.packGeneration=generation;
    if (state.failed || state.pool.values.empty() || !context.mImpl) return;
    auto& renderers=client.getBlockEntityRenderDispatcher().mRenderers.get();
    auto* moving=static_cast<MovingBlockActorRenderer*>(renderers[BlockActorRendererId::MovingBlock].get());
    auto* lightTexture=client.getLightTexture();
    auto& stack=screen.camera.worldMatrixStack.get();
    if (!moving || !lightTexture || stack.stack->empty()) return;
    auto camera=context.mImpl->mCameraPosition.get();
    auto base=stack.top()._m.get();
    auto& region=player->getDimensionBlockSource();
    Texture atlas=moving->mAtlasTexture.get(); // borrow native block atlas for this submission only
    auto const& material=moving->mBlockMaterials[static_cast<int>(BlockRenderLayer::RenderlayerBlend)].get();
    for (auto const& ptr:state.pool.values) {
        auto& hole=*ptr;
        if (!hole.prepared) {
            auto const& m=hole.message;
            auto const& block=region.getBlock(BlockPos{m.block.x,m.block.y,m.block.z});
            // Vanilla destruction-particle sprite, independent of the hit face.
            auto sprite=LevelRendererPlayer::getDestructionParticlesTexture(player->getLevel().getIRandom(),block);
            hole.uv=h::patch({sprite._u0,sprite._v0,sprite._u1,sprite._v1},hole.u,hole.v);
            if (hole.diagnostic) {
                // Log native metadata while the sprite is alive; never retain
                // texture-set pointers/handles across reloads or use its block
                // PBR handle as a substitute for per-hole emission.
                log().info("[hole-client] source block=({},{},{}) sourceFile={} textureSetTranslation={} layer=Color(0) spritePBR={} submittedPBR={} atlasUV=({:.9f},{:.9f})..({:.9f},{:.9f}) texSize={}x{} sourceSize={}x{} offsets={}/{}",
                    m.block.x,m.block.y,m.block.z,sprite.sourceFileLocation->mPath->value,
                    sprite.textureSetTranslationIndex,sprite.mPBRTextureDataHandle,h::NoPbr,
                    sprite._u0,sprite._v0,sprite._u1,sprite._v1,
                    sprite._texSizeW,sprite._texSizeH,sprite._sourceImageWidth,sprite._sourceImageHeight,hole.u,hole.v);
                if (auto* texture=std::get_if<mce::TexturePtr>(&atlas)) {
                    auto const& location=texture->mResourceLocationPtr.get();
                    auto const& data=texture->mClientTexture.get();
                    // Resolve through the typed native layer API, not a guessed
                    // texture-set translation layout. This comparison is CPU
                    // resource evidence, not a GPU capture.
                    std::optional<mce::TexturePtr> color;
                    if (location) color.emplace(textures->getTexture(*location,false,std::nullopt,cg::TextureSetLayerType::Color));
                    log().info("[hole-client] atlas block=({},{},{}) resource={} requestedLayer=Color(0) colorResourceMatch={} loaded={} boundSize={}x{}",
                        m.block.x,m.block.y,m.block.z,location ? location->mPath->value : "<unavailable>",
                        data && color && data==color->mClientTexture.get(),bool(data),
                        data ? data->mTextureDescription->mWidth : 0,data ? data->mTextureDescription->mHeight : 0);
                }
            }
            hole.prepared=true;
        }
        build(screen,hole);
        BrightnessPair brightness; brightness.sky->mValue=h::light(hole.age); brightness.block->mValue=h::light(hole.age);
        ActorShaderManager::setupShaderParameters(screen,region,brightness,glm::vec4(1),1.f,true,
            *lightTexture,Vec2{1,1},Vec4{0,0,0,0});
        auto relative=hole.message.hit-glm::dvec3{camera.x,camera.y,camera.z};
        MatrixScope matrix(stack);
        matrix.ref.mat->_m=glm::translate(base,glm::vec3(relative));
        {
            h::SingleBlockScope flags(screen.isDrawingMovingBlock,screen.isAlphaMaskedTintEnabled);
            hole.mesh->renderMesh(screen,material,atlas,0,4,OffscreenCaptureDescription{},nullptr);
        }
        if (hole.diagnostic && !hole.drawLogged) {
            hole.drawLogged=true;
            log().info("[hole-client] draw backend={} encoding=native-UVBias block=({},{},{}) particleUV=({:.9f},{:.9f})..({:.9f},{:.9f}) life={} light={} alpha={:.4f} SingleBlock=true tangents=4 PBR=65535",
                lighting==1 ? "RTX" : lighting==2 ? "deferred" : "normal",hole.message.block.x,hole.message.block.y,hole.message.block.z,
                hole.uv.x,hole.uv.y,hole.uv.z,hole.uv.w,hole.life,h::light(hole.age),hole.meshAlpha);
        }
    }
}
// Fresh production hook. Primary LevelRendererCamera override, original always first.
LL_TYPE_INSTANCE_HOOK(HoleEffects,ll::memory::HookPriority::Normal,LevelRendererPlayer,
    &LevelRendererPlayer::$renderEntityEffects,void,BaseActorRenderContext& context) {
    auto boundary=particleboundary::Scope::render(context);
    origin(context);
    if (!shooter::worldToken() || !shooter::ownsClient(&context.mClientInstance)) return;
    fovdiag::projection(context.mClientInstance, context.mScreenContext.camera, context.mScreenContext.isDrawingFirstPersonObjects);
    ammo::draw(*this,context);
    std::lock_guard lock(mutex);
    if (!state.enabled) return;
    try { draw(context); }
    catch (std::exception const& e) {
        if (!state.failed) log().error("[hole-client] draw disabled until lifecycle/resource reset: {}",e.what());
        state.failed=true;
    } catch (...) {
        if (!state.failed) log().error("[hole-client] draw disabled until lifecycle/resource reset");
        state.failed=true;
    }
}
LL_TYPE_INSTANCE_HOOK(HolePacksChanged,ll::memory::HookPriority::Normal,ClientInstance,
    &ClientInstance::$onActiveResourcePacksChanged,void,
    Bedrock::NotNullNonOwnerPtr<ActorResourceDefinitionGroup> const& definitions) {
    bool owned=shooter::ownsClient(thisFor<IClientInstance>());
    struct ProbeReloadScope {
        bool owned;
        explicit ProbeReloadScope(bool value):owned(value) { if (owned) { particleprobe::resourceReload(true); campfiretrail::resourceReload(true); } }
        ~ProbeReloadScope() { if (owned) { particleprobe::resourceReload(false); campfiretrail::resourceReload(false); } }
    } probeReload(owned);
    if (owned) clear();
    origin(definitions);
}
} // namespace
void clear() { ammo::clear(); std::lock_guard lock(mutex); clearLocked("world/resource reload"); }
void tick() {
    if (!shooter::worldToken()) return;
    auto client=ll::service::getClientInstance();
    if (!client || !shooter::ownsClient(&*client)) return;
    auto* player=client->getLocalPlayer(); if (!player) return;
    std::lock_guard lock(mutex);
    if (!state.enabled) return;
    sync(shooter::worldToken(),player->getDimensionId());
    auto& region=player->getDimensionBlockSource();
    for (auto it=state.pool.values.begin();it!=state.pool.values.end();) {
        auto& hole=**it; ++hole.age;
        auto why=hole.age>=hole.life ? h::Removal::Expired : native::holeAttachment(region,hole.message);
        if (why!=h::Removal::Keep) { removed(hole,h::reason(why)); it=state.pool.values.erase(it); }
        else ++it;
    }
    receive(*player); // newly received particles start at age zero
}
void enable() {
    configure(); state.enabled=true;
    effectsHook=HoleEffects::hook()==0; packsHook=HolePacksChanged::hook()==0;
    if (!effectsHook || !packsHook) {
        state.enabled=false;
        log().error("[hole-client] required hook unavailable; holes disabled: effects={} packs={}",effectsHook,packsHook);
    }
    command=ll::event::EventBus::getInstance().emplaceListener<ll::event::ClientCommandRegisterEvent>([](auto&) {
        auto& cmd=ll::command::CommandRegistrar::getClientInstance().getOrCreateCommand("taczhole","TACZ bullet-hole diagnostics");
        cmd.overload<DiagnosticParams>().text("diag").required("count").execute([](CommandOrigin const&,CommandOutput& out,DiagnosticParams const& p) {
            if (!shooter::worldToken()) return out.error("No world session");
            if (p.count<0 || p.count>64) return out.error("diag: 0 stops; 1..64 holes, 20 seconds");
            {
                std::lock_guard lock(mutex);
                if (Clock::now()<state.rearmAfter) return out.error("Wait one second before rearming diagnostics");
                state.rearmAfter=Clock::now()+std::chrono::seconds(1);
                state.diagnostic=p.count; state.deadline=Clock::now()+std::chrono::seconds(20);
                for (auto& hole:state.pool.values) hole->diagnostic=false;
            }
            net::HoleDiagnosticPacket{unsigned(p.count)}.sendToServer();
            out.success("Hole diagnostics armed on client/server: "+std::to_string(p.count));
        });
    });
}
void disable() {
    if (command) ll::event::EventBus::getInstance().removeListener(command); command=nullptr;
    if (effectsHook) HoleEffects::unhook(); if (packsHook) HolePacksChanged::unhook();
    effectsHook=packsHook=false;
    std::lock_guard lock(mutex); clearLocked("disable"); state.enabled=false;
}
} // namespace tacz::client::holes
