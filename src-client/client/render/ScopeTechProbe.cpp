#include "client/render/ScopeTechProbe.h"
#include "client/render/SkinnedPbrDraw.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <cstring>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <type_traits>
#include <unordered_set>
#include <variant>
#include <vector>

#include <fmt/format.h>
#include <glm/glm.hpp>

#include "ll/api/command/CommandHandle.h"
#include "ll/api/command/CommandRegistrar.h"
#include "ll/api/event/EventBus.h"
#include "ll/api/event/ListenerBase.h"
#include "ll/api/event/command/ClientCommandRegisterEvent.h"
#include "ll/api/io/Logger.h"
#include "ll/api/memory/Hook.h"
#include "ll/api/service/Bedrock.h"

#include "mc/client/game/ClientInstance.h"
#include "mc/client/game/IClientInstance.h"
#include "mc/client/gui/screens/ScreenContext.h"
#include "mc/client/model/models/SkinnedMesh.h"
#include "mc/client/renderer/BaseActorRenderContext.h"
#include "mc/client/renderer/RenderMaterialGroup.h"
#include "mc/client/renderer/SupplementaryFieldAutoGenerationMode.h"
#include "mc/client/renderer/Tessellator.h"
#include "mc/client/renderer/TextureGroup.h"
#include "mc/client/renderer/actor/ActorRenderDispatcher.h"
#include "mc/client/renderer/blockactor/BlockActorRenderDispatcher.h"
#include "mc/client/renderer/blockactor/MovingBlockActorRenderer.h"
#include "mc/deps/core/container/Blob.h"
#include "mc/deps/core/file/PathView.h"
#include "mc/deps/core/image/Image.h"
#include "mc/deps/core/image/ImageFormat.h"
#include "mc/deps/core/image/ImageUsage.h"
#include "mc/deps/core/math/AlphaUsage.h"
#include "mc/deps/core/math/Matrix.h"
#include "mc/deps/core/renderer/RenderMaterialInfo.h"
#include "mc/deps/core/resource/ResourceFileSystem.h"
#include "mc/deps/core/resource/ResourceLocation.h"
#include "mc/deps/core/string/HashedString.h"
#include "mc/deps/core_graphics/ImageBuffer.h"
#include "mc/deps/core_graphics/TextureSetLayerType.h"
#include "mc/deps/core_graphics/enums/PrimitiveMode.h"
#include "mc/deps/core_graphics/enums/RenderState.h"
#include "mc/deps/core_graphics/enums/StencilOp.h"
#include "mc/deps/minecraft_renderer/renderer/BedrockTexture.h"
#include "mc/deps/minecraft_renderer/renderer/MaterialPtr.h"
#include "mc/deps/minecraft_renderer/renderer/MaterialVariants.h"
#include "mc/deps/minecraft_renderer/renderer/Mesh.h"
#include "mc/deps/minecraft_renderer/renderer/MeshData.h"
#include "mc/deps/minecraft_renderer/renderer/RenderMaterial.h"
#include "mc/deps/minecraft_renderer/renderer/TexturePtr.h"
#include "mc/deps/minecraft_renderer/resources/ClientPBRTextureData.h"
#include "mc/deps/minecraft_renderer/resources/ClientTexture.h"
#include "mc/deps/minecraft_renderer/resources/MERSUniformData.h"
#include "mc/deps/minecraft_renderer/resources/OffscreenCaptureDescription.h"
#include "mc/deps/minecraft_renderer/resources/ServerTexture.h"
#include "mc/deps/renderer/Camera.h"
#include "mc/deps/renderer/MatrixStack.h"
#include "mc/deps/renderer/ShaderColor.h"
#include "mc/external/bgfx/Context.h"
#include "mc/external/bgfx/Frame.h"
#include "mc/external/bgfx/RendererContextD3D12.h"
#include "mc/external/bgfx/View.h"
#include "mc/external/bgfx/ViewStats.h"
#include "mc/external/bgfx/bgfx.h"
#include "mc/server/commands/CommandFlag.h"
#include "mc/server/commands/CommandOrigin.h"
#include "mc/server/commands/CommandOutput.h"
#include "mc/server/commands/CommandPermissionLevel.h"
#include "mc/server/commands/CommandRegistry.h"
#include "mc/world/actor/Actor.h"
#include "mc/world/level/block/BlockRenderLayer.h"
#include "mc/world/level/block/actor/BlockActorRendererId.h"

#include "mod/TaczMod.h"
#include "model/BulletHole.h"

namespace tacz::client::scopeprobe {

struct D3D12ResourceInfo {
    bool     valid   = false;
    uint64_t width   = 0;
    uint32_t height  = 0;
    int      format  = 0;
    uint32_t samples = 0;
    uint32_t flags   = 0;
};

D3D12ResourceInfo queryD3D12ResourceDesc(void* resourcePtr);

namespace {

using TextureVariant = std::variant<std::monostate, mce::TexturePtr, mce::ClientTexture, mce::ServerTexture>;

using BgfxSubmitFn =
    void (bgfx::d3d12::RendererContextD3D12::*)(bgfx::Frame*, bgfx::ClearQuad&, bgfx::TextVideoMemBlitter&);
static_assert(std::is_same_v<decltype(&bgfx::d3d12::RendererContextD3D12::$submit), BgfxSubmitFn>);

using ActorRenderFn = void (ActorRenderDispatcher::*)(BaseActorRenderContext&, Actor&, bool);
static_assert(
    std::is_same_v<decltype(static_cast<ActorRenderFn>(&ActorRenderDispatcher::render)), ActorRenderFn>
);

using SkinnedMeshDrawFn = void (SkinnedMesh::*)(
    ScreenContext&,
    dragon::RenderMetadata const&,
    RenderController const*,
    uint,
    MaterialVariants const&,
    ClientPBRTextureData const&,
    SortedMeshDrawList*,
    std::optional<glm::mat4x4> const&,
    std::optional<MERSUniformData> const&,
    ShadowContext,
    bool
);
static_assert(std::is_same_v<decltype(&SkinnedMesh::draw), SkinnedMeshDrawFn>);

ll::io::Logger& logger() { return TaczMod::getInstance().getSelf().getLogger(); }

std::mutex probeMutex;

// --- Shared Lighting & Dump State ---
std::atomic<int>  currentLightingMode{-1};
std::atomic<bool> stencilInfoDumped{false};
std::atomic<bool> stencilTestEnabled{false};
std::atomic<int>  stencilTestLoggedLighting{-1};

// Track one auto-dump per lighting mode (0=Normal, 1=RTX, 2=Deferred) plus manual re-arms.
std::atomic<uint8_t> bgfxDumpedModesMask{0};
std::atomic<bool>    bgfxDumpRequested{true};

std::atomic<int>                thermalDumpRemaining{8};
std::unordered_set<std::string> dumpedActorTypes;

// --- Command Registration ---
ll::event::ListenerPtr clientCommandListener;

// --- Probe A: Material Helpers & Cloned Stencil Test State ---
bool isResolved(mce::MaterialPtr const& mat) {
    auto const* info = mat.mRenderMaterialInfoPtr.get();
    return info && info->mPtr.get() != nullptr;
}

std::optional<mce::MaterialPtr> resolveGroupMaterial(char const* name) {
    mce::MaterialPtr mat(mce::RenderMaterialGroup::switchable(), HashedString{name});
    if (isResolved(mat)) return mat;
    mce::MaterialPtr fallback(mce::RenderMaterialGroup::common(), HashedString{name});
    if (isResolved(fallback)) return fallback;
    return std::nullopt;
}

mce::MaterialPtr const* resolveMovingBlockMaterial(IClientInstance& client, BlockRenderLayer layer) {
    auto& dispatcher = client.getBlockEntityRenderDispatcher();
    auto* moving     = static_cast<MovingBlockActorRenderer*>(
        dispatcher.mRenderers.get()[BlockActorRendererId::MovingBlock].get()
    );
    if (!moving) return nullptr;
    auto const& mat = moving->mBlockMaterials[static_cast<int>(layer)].get();
    return isResolved(mat) ? &mat : nullptr;
}

void logMaterialDescriptor(char const* label, mce::MaterialPtr const& mat) {
    auto const* info = mat.mRenderMaterialInfoPtr.get();
    auto*       rm   = info ? info->mPtr.get() : nullptr;
    if (!rm) {
        logger().info("[probe-A] material={} resolved=0", label);
        return;
    }
    auto const& ds   = rm->depthStencilStateDescription.get();
    auto const& bl   = rm->blendStateDescription.get();
    auto const& ff   = ds.frontFace.get();
    auto const& bf   = ds.backFace.get();
    auto const  mtyp = rm->getMaterialType();
    logger().info(
        "[probe-A] mat={} full=\"{}\" stateMask=0x{:04x} matType={} blend(en={},src={},dst={},mask=0x{:x}) "
        "depth(test={},func={},wMask={}) stencil(test={},rMask=0x{:x},wMask=0x{:x},ref={},orig={},ovw={}) "
        "front(fn={},dpFail={},pass={},fail={}) back(fn={},dpFail={},pass={},fail={})",
        label,
        rm->mFullMaterialName.get(),
        static_cast<uint16_t>(rm->mStateMask),
        mtyp ? static_cast<int>(*mtyp) : -1,
        bl.enableBlend,
        static_cast<int>(bl.blendSource),
        static_cast<int>(bl.blendDestination),
        static_cast<unsigned>(bl.colorWriteMask),
        ds.depthTestEnabled,
        static_cast<int>(ds.depthFunc),
        static_cast<int>(ds.depthWriteMask),
        ds.stencilTestEnabled,
        ds.stencilReadMask,
        ds.stencilWriteMask,
        static_cast<unsigned>(ds.stencilRef),
        static_cast<unsigned>(ds.originalStencilRef),
        ds.overwroteStencilRef,
        static_cast<int>(ff.stencilFunc),
        static_cast<int>(ff.stencilDepthFailOp),
        static_cast<int>(ff.stencilPassOp),
        static_cast<int>(ff.stencilFailOp),
        static_cast<int>(bf.stencilFunc),
        static_cast<int>(bf.stencilDepthFailOp),
        static_cast<int>(bf.stencilPassOp),
        static_cast<int>(bf.stencilFailOp)
    );
}

void dumpVanillaStencilMaterials() {
    static constexpr std::array<char const*, 6> kNames = {
        "shadow_front",
        "shadow_back",
        "shadow_overlay",
        "entity_alphatest",
        "moving_block_alphatest",
        "moving_block_blend",
    };
    for (char const* name : kNames) {
        if (auto mat = resolveGroupMaterial(name)) {
            logMaterialDescriptor(name, *mat);
        } else {
            logger().info("[probe-A] mat={} groupLookup=missing", name);
        }
    }
    if (auto client = ll::service::getClientInstance()) {
        if (auto* mbAlpha = resolveMovingBlockMaterial(*client, BlockRenderLayer::RenderlayerAlphatest)) {
            logMaterialDescriptor("moving_renderer_alphatest", *mbAlpha);
        }
        if (auto* mbBlend = resolveMovingBlockMaterial(*client, BlockRenderLayer::RenderlayerBlend)) {
            logMaterialDescriptor("moving_renderer_blend", *mbBlend);
        }
    }
}

struct ProbeStencilState {
    bool                                built         = false;
    bool                                failed        = false;
    int                                 lighting      = -1;
    std::string                         parentName;
    std::shared_ptr<mce::RenderMaterialInfo> writeInfo;
    std::shared_ptr<mce::RenderMaterialInfo> testInfo;
    std::shared_ptr<mce::RenderMaterialInfo> clearInfo;
    std::optional<mce::MaterialPtr>     writeMat;
    std::optional<mce::MaterialPtr>     testMat;
    std::optional<mce::MaterialPtr>     clearMat;
    std::unique_ptr<mce::Mesh>          smallQuad;
    std::unique_ptr<mce::Mesh>          bigQuad;
    std::weak_ptr<mce::TextureGroup>    texOwner;
    std::unique_ptr<ResourceLocation>   texLoc;
    TextureVariant                      whiteTex;

    void reset() {
        smallQuad.reset();
        bigQuad.reset();
        whiteTex = {};
        if (auto owner = texOwner.lock(); owner && texLoc) {
            owner->unloadTexture(*texLoc, false);
        }
        texLoc.reset();
        texOwner.reset();
        writeMat.reset();
        testMat.reset();
        clearMat.reset();
        writeInfo.reset();
        testInfo.reset();
        clearInfo.reset();
        parentName.clear();
        lighting = -1;
        built    = false;
        failed   = false;
    }
};

auto& probeStencilState = *new ProbeStencilState;

mce::MaterialPtr makeClonedMaterial(
    mce::MaterialPtr const&                  parentPtr,
    std::shared_ptr<mce::RenderMaterialInfo>& infoOut,
    char const*                               tag
) {
    infoOut              = std::make_shared<mce::RenderMaterialInfo>();
    infoOut->mHashedName = HashedString{tag};
    infoOut->mPtr        = std::make_unique<mce::RenderMaterial>(*parentPtr.mRenderMaterialInfoPtr->mPtr);
    mce::MaterialPtr out(parentPtr);
    out.mRenderMaterialInfoPtr = infoOut;
    return out;
}

std::unique_ptr<mce::Mesh> buildNdcQuad(ScreenContext& screen, float halfSize, float r, float g, float b, float a) {
    Tessellator tess(screen.tessellator.mBufferResourceService);
    tess.begin({}, mce::PrimitiveMode::QuadList, 4, false);
    tess.color(r, g, b, a);
    auto emit = [&](float x, float y, float u, float v) {
        tess.mNextUV[0]         = glm::vec2(u, v);
        tess.mNextUV[1]         = glm::vec2(15.f / 16.f, 15.f / 16.f);
        tess.mNextNormal        = glm::vec4(0.f, 0.f, 1.f, 0.f);
        tess.mNextPBRTextureIdx = 65535;
        tess.vertex(x, y, -0.5f);
    };
    emit(-halfSize, -halfSize, 0.f, 1.f);
    emit(halfSize, -halfSize, 1.f, 1.f);
    emit(halfSize, halfSize, 1.f, 0.f);
    emit(-halfSize, halfSize, 0.f, 0.f);
    return std::make_unique<mce::Mesh>(tess.end(
        Tessellator::UploadMode::Buffered,
        "tacz probe stencil quad",
        static_cast<SupplementaryFieldAutoGenerationMode>(3)
    ));
}

bool ensureProbeStencilState(BaseActorRenderContext& context, int lighting) {
    auto group = context.mClientInstance.getTextureGroup();
    if (!group) return false;
    if (probeStencilState.built && probeStencilState.lighting == lighting
        && probeStencilState.texOwner.lock() == group) {
        return !probeStencilState.failed;
    }
    probeStencilState.reset();
    probeStencilState.lighting = lighting;
    probeStencilState.built    = true;

    try {
        auto shadowFrontOpt   = resolveGroupMaterial("shadow_front");
        auto shadowOverlayOpt = resolveGroupMaterial("shadow_overlay");
        if (!shadowFrontOpt || !shadowOverlayOpt) {
            logger().warn("[probe-A] Cannot build cloned stencil materials: shadow_front/shadow_overlay missing");
            probeStencilState.failed = true;
            return false;
        }
        auto const& sfDs        = shadowFrontOpt->mRenderMaterialInfoPtr->mPtr->depthStencilStateDescription.get();
        auto const& soDs        = shadowOverlayOpt->mRenderMaterialInfoPtr->mPtr->depthStencilStateDescription.get();
        auto const  alwaysFunc  = sfDs.frontFace.get().stencilFunc;
        auto const  overlayFunc = soDs.frontFace.get().stencilFunc;
        uint8_t const overlayRef = soDs.stencilRef;
        uint8_t const testRef    = (overlayRef == 0u) ? 0x00u : 0x04u;
        auto const  depthNone   = sfDs.depthWriteMask;
        logger().info(
            "[probe-A] template overlayRef={} testFunc={} testRef=0x{:02x}",
            static_cast<unsigned>(overlayRef),
            static_cast<int>(overlayFunc),
            static_cast<unsigned>(testRef)
        );

        std::optional<mce::MaterialPtr> parentOpt;
        if (lighting == 2) {
            if (auto* mb = resolveMovingBlockMaterial(context.mClientInstance, BlockRenderLayer::RenderlayerAlphatest)) {
                parentOpt                    = *mb;
                probeStencilState.parentName = "moving_renderer_alphatest";
            }
        }
        if (!parentOpt) {
            parentOpt                    = resolveGroupMaterial("entity_alphatest");
            probeStencilState.parentName = "entity_alphatest";
        }
        if (!parentOpt) {
            logger().warn("[probe-A] No parent material for cloned stencil test");
            probeStencilState.failed = true;
            return false;
        }

        constexpr uint16_t kCommonFlags =
            static_cast<uint16_t>(mce::RenderState::DisableDepthTest)
            | static_cast<uint16_t>(mce::RenderState::DisableDepthWrite)
            | static_cast<uint16_t>(mce::RenderState::DisableCulling)
            | static_cast<uint16_t>(mce::RenderState::EnableStencilTest);
        constexpr uint16_t kClearMask = static_cast<uint16_t>(mce::RenderState::Blending);

        // 1. Write stencil mask = 0x04 in bits 2-3 (0x0C), no color/depth write.
        probeStencilState.writeMat =
            makeClonedMaterial(*parentOpt, probeStencilState.writeInfo, "tacz_probe_stencil_write");
        {
            auto& rm = *probeStencilState.writeInfo->mPtr;
            auto  m  = (static_cast<uint16_t>(rm.mStateMask) & ~kClearMask) | kCommonFlags
                    | static_cast<uint16_t>(mce::RenderState::DisableColorWrite)
                    | static_cast<uint16_t>(mce::RenderState::StencilWrite);
            rm.mStateMask                         = static_cast<mce::RenderState>(m);
            rm.blendStateDescription->enableBlend = false;
            rm.blendStateDescription->colorWriteMask = 0;
            auto& ds                              = rm.depthStencilStateDescription.get();
            ds.depthTestEnabled                   = false;
            ds.depthWriteMask                     = depthNone;
            ds.stencilTestEnabled                 = true;
            ds.stencilReadMask                    = 0x0Cu;
            ds.stencilWriteMask                   = 0x0Cu;
            ds.stencilRef                         = 0x04u;
            ds.originalStencilRef                 = 0x04u;
            ds.overwroteStencilRef                = true;
            mce::StencilFaceDescription face{};
            face.stencilFunc        = alwaysFunc;
            face.stencilDepthFailOp = mce::StencilOp::Keep;
            face.stencilPassOp      = mce::StencilOp::Replace;
            face.stencilFailOp      = mce::StencilOp::Keep;
            ds.frontFace            = face;
            ds.backFace             = face;
        }

        // 2. Test stencil Equal 0x04 on bits 2-3 (0x0C), color enabled.
        probeStencilState.testMat =
            makeClonedMaterial(*parentOpt, probeStencilState.testInfo, "tacz_probe_stencil_test");
        {
            auto& rm = *probeStencilState.testInfo->mPtr;
            auto  m  = (static_cast<uint16_t>(rm.mStateMask)
                       & ~(kClearMask | static_cast<uint16_t>(mce::RenderState::DisableColorWrite)
                           | static_cast<uint16_t>(mce::RenderState::DisableAlphaWrite)
                           | static_cast<uint16_t>(mce::RenderState::StencilWrite)))
                    | kCommonFlags;
            rm.mStateMask                            = static_cast<mce::RenderState>(m);
            rm.blendStateDescription->enableBlend    = false;
            rm.blendStateDescription->colorWriteMask = 0x0Fu;
            auto& ds                                 = rm.depthStencilStateDescription.get();
            ds.depthTestEnabled                      = false;
            ds.depthWriteMask                        = depthNone;
            ds.stencilTestEnabled                    = true;
            ds.stencilReadMask                       = 0x0Cu;
            ds.stencilWriteMask                      = 0x00u;
            ds.stencilRef                            = testRef;
            ds.originalStencilRef                    = testRef;
            ds.overwroteStencilRef                   = true;
            mce::StencilFaceDescription face{};
            face.stencilFunc        = overlayFunc;
            face.stencilDepthFailOp = mce::StencilOp::Keep;
            face.stencilPassOp      = mce::StencilOp::Keep;
            face.stencilFailOp      = mce::StencilOp::Keep;
            ds.frontFace            = face;
            ds.backFace             = face;
        }

        // 3. Clear bits 2-3 back to 0 cleanly.
        probeStencilState.clearMat =
            makeClonedMaterial(*parentOpt, probeStencilState.clearInfo, "tacz_probe_stencil_clear");
        {
            auto& rm = *probeStencilState.clearInfo->mPtr;
            auto  m  = (static_cast<uint16_t>(rm.mStateMask) & ~kClearMask) | kCommonFlags
                    | static_cast<uint16_t>(mce::RenderState::DisableColorWrite)
                    | static_cast<uint16_t>(mce::RenderState::StencilWrite);
            rm.mStateMask                            = static_cast<mce::RenderState>(m);
            rm.blendStateDescription->enableBlend    = false;
            rm.blendStateDescription->colorWriteMask = 0;
            auto& ds                                 = rm.depthStencilStateDescription.get();
            ds.depthTestEnabled                      = false;
            ds.depthWriteMask                        = depthNone;
            ds.stencilTestEnabled                    = true;
            ds.stencilReadMask                       = 0x0Cu;
            ds.stencilWriteMask                      = 0x0Cu;
            ds.stencilRef                            = 0x00u;
            ds.originalStencilRef                    = 0x00u;
            ds.overwroteStencilRef                   = true;
            mce::StencilFaceDescription face{};
            face.stencilFunc        = alwaysFunc;
            face.stencilDepthFailOp = mce::StencilOp::Keep;
            face.stencilPassOp      = mce::StencilOp::Zero;
            face.stencilFailOp      = mce::StencilOp::Keep;
            ds.frontFace            = face;
            ds.backFace             = face;
        }

        // 1x1 white texture
        std::array<uint8_t, 4> whitePx{255, 255, 255, 255};
        mce::Image             img(1, 1, mce::ImageFormat::RGBA8Unorm, mce::ImageUsage::SRGB);
        img.mAlphaUsage = mce::AlphaUsage::Transparent;
        img.setRawImage(mce::Blob(whitePx.data(), whitePx.size()));
        cg::ImageBuffer imgBuf(std::move(img));
        probeStencilState.texLoc = std::make_unique<ResourceLocation>(
            Core::PathView("tacz/runtime/probe/stencil_white"),
            ResourceFileSystem::Raw
        );
        auto& tex                  = group->uploadTexture(*probeStencilState.texLoc, std::move(imgBuf));
        probeStencilState.texOwner = group;
        probeStencilState.whiteTex = mce::TexturePtr(tex, *probeStencilState.texLoc, cg::TextureSetLayerType::Color);

        probeStencilState.smallQuad = buildNdcQuad(context.mScreenContext, 0.12f, 1.0f, 1.0f, 1.0f, 1.0f);
        probeStencilState.bigQuad   = buildNdcQuad(context.mScreenContext, 0.24f, 0.0f, 1.0f, 1.0f, 1.0f);

        logMaterialDescriptor("probe_write", *probeStencilState.writeMat);
        logMaterialDescriptor("probe_test", *probeStencilState.testMat);
        return true;
    } catch (std::exception const& e) {
        logger().error("[probe-A] Cloned stencil setup failed: {}", e.what());
        probeStencilState.failed = true;
        return false;
    } catch (...) {
        logger().error("[probe-A] Cloned stencil setup failed (unknown exception)");
        probeStencilState.failed = true;
        return false;
    }
}

void popStack(MatrixStack::MatrixStackRef& ref) {
    ref.stack->_isDirty = true;
    if (ref.stack->sortOrigin->has_value() && (ref.stack->stack->size() - 1) <= ref.stack->sortOrigin->value()) {
        ref.stack->sortOrigin->reset();
    }
    ref.stack->stack->pop_back();
    ref.mat   = nullptr;
    ref.stack = nullptr;
}

// --- Probe B2: bgfx D3D12 Submit Hook (Strictly Read-Only) ---
void logD3D12Resource(char const* tag, void* res) {
    auto const info = queryD3D12ResourceDesc(res);
    if (!info.valid) {
        logger().info("[probe-B2] {} = null", tag);
        return;
    }
    logger().info(
        "[probe-B2] {} = {}x{} fmt={} samples={} flags=0x{:x}",
        tag,
        info.width,
        info.height,
        info.format,
        info.samples,
        info.flags
    );
}

void inspectBgfxFrame(bgfx::d3d12::RendererContextD3D12 const& renderer, bgfx::Frame const* frame) {
    if (!frame) return;
    auto const& res         = renderer.m_resolution.get();
    uint const  bbIdx       = renderer.m_backBufferColorIdx;
    uint16_t    numViewStat = frame->m_numViewStats;
    logger().info(
        "[probe-B2] frame={} lighting={} res={}x{} threads={} bbIdx={} renderItems={} blitItems={} viewStats={} dev={} sc={}",
        frame->m_frameNum,
        currentLightingMode.load(std::memory_order_relaxed),
        res.width,
        res.height,
        renderer.m_numRecordingThreads,
        bbIdx,
        frame->m_numRenderItems,
        frame->m_numBlitItems,
        numViewStat,
        renderer.m_device != nullptr,
        renderer.m_swapChain != nullptr
    );
    auto const& bbArr = renderer.m_backBufferColor;
    if (bbIdx < 3) logD3D12Resource("backBufferColor[cur]", bbArr[bbIdx]);
    logD3D12Resource("backBufferDepthStencil", renderer.m_backBufferDepthStencil);
    logD3D12Resource("msaaRenderTarget", renderer.m_msaaRenderTarget);

    bgfx::Context*               ctx     = bgfx::s_ctx();
    uint16_t const               numStat = std::min<uint16_t>(numViewStat, 256);
    std::array<std::string, 256> statNames;
    for (uint16_t i = 0; i < numStat; ++i) {
        auto const& vs  = frame->m_viewStats[i].get();
        uint16_t const vid = vs.view;
        if (vid < 256) {
            char nameBuf[257]{};
            std::memcpy(nameBuf, vs.name, 256);
            statNames[vid] = nameBuf;
        }
    }

    std::array<uint32_t, 256> drawsByRemapped{};
    uint32_t const            numItems = std::min<uint32_t>(frame->m_numRenderItems, 65536u);
    for (uint32_t i = 0; i < numItems; ++i) {
        uint64_t const sortKey = frame->m_sortKeys[i];
        uint8_t const  remapped = static_cast<uint8_t>((sortKey >> 56) & 0xFFu);
        ++drawsByRemapped[remapped];
    }

    for (uint16_t order = 0; order < 256; ++order) {
        uint16_t const rawRemap = frame->m_viewRemap[order];
        uint16_t const vid      = rawRemap < 256 ? rawRemap : order;
        auto const&    v        = frame->m_view[vid].get();
        uint16_t       fbh      = 0xFFFFu;
        std::memcpy(&fbh, &v.m_fbh, sizeof(uint16_t));
        uint16_t rect[4]{};
        std::memcpy(rect, &v.m_rect, sizeof(rect));
        uint32_t const draws = drawsByRemapped[order];
        if (draws == 0 && fbh == 0xFFFFu && statNames[vid].empty()) {
            continue;
        }

        bool        isWin = false;
        std::string thStr;
        if (ctx && fbh < 128) {
            auto const& fbRef = ctx->m_frameBufferRef[fbh].get();
            isWin             = fbRef.m_window;
            uint16_t th[8]{};
            std::memcpy(th, &fbRef.un.get().m_th, sizeof(th));
            for (int a = 0; a < 8; ++a) {
                if (th[a] == 0xFFFFu) continue;
                if (!thStr.empty()) thStr += ",";
                thStr += std::to_string(th[a]);
            }
        }
        logger().info(
            "[probe-B2] ord={:03d} vid={:3d} name=\"{}\" draws={} rect=({},{},{}x{}) fbh={} win={} th=[{}] mode={}",
            order,
            vid,
            statNames[vid],
            draws,
            rect[0],
            rect[1],
            rect[2],
            rect[3],
            fbh,
            isWin ? 1 : 0,
            thStr,
            static_cast<unsigned>(v.m_mode)
        );
    }
}

bool bgfxSubmitHooked   = false;
bool actorRenderHooked  = false;
bool skinnedDrawHooked  = false;

LL_TYPE_INSTANCE_HOOK(
    BgfxD3D12SubmitProbeHook,
    ll::memory::HookPriority::Normal,
    bgfx::d3d12::RendererContextD3D12,
    &bgfx::d3d12::RendererContextD3D12::$submit,
    void,
    bgfx::Frame*               _render,
    bgfx::ClearQuad&           _clearQuad,
    bgfx::TextVideoMemBlitter& _textVideoMemBlitter
) {
    if (_render && bgfxDumpRequested.exchange(false, std::memory_order_acq_rel)) {
        try {
            std::lock_guard lock(probeMutex);
            inspectBgfxFrame(*this, _render);
        } catch (std::exception const& e) {
            logger().warn("[probe-B2] inspect failed: {}", e.what());
        } catch (...) {
            logger().warn("[probe-B2] inspect failed (unknown exception)");
        }
    }
    origin(_render, _clearQuad, _textVideoMemBlitter);
}

// --- Probe C: Entity SkinnedMesh CPU Vertex Inspector (Strictly Read-Only) ---
thread_local std::string currentActorType;
thread_local int         currentActorDepth = 0;

struct MeshProbeStats {
    bool     valid   = false;
    uint     vtx     = 0;
    size_t   pos     = 0;
    size_t   boneIds = 0;
    size_t   raw     = 0;
    uint16_t stride  = 0;
    uint16_t mask    = 0;
    uint8_t  split   = 0;
};

MeshProbeStats readMeshStats(mce::Mesh const& mesh) {
    MeshProbeStats s;
    s.valid = mesh.isValid();
    if (!s.valid) return s;
    s.vtx               = mesh.mVertexCount.get().value_or(0);
    auto const& data    = mesh.mMeshData.get();
    s.pos               = data.mPositions.get().size();
    s.boneIds           = data.mBoneId0s.get().size();
    s.raw               = mesh.mRawData.get().size();
    std::array<unsigned char, 110> layout{};
    std::memcpy(layout.data(), &mesh.mVertexLayout, layout.size());
    std::memcpy(&s.mask, layout.data(), sizeof(uint16_t));
    std::memcpy(&s.stride, layout.data() + 0x20, sizeof(uint16_t));
    s.split = layout[0x6c];
    return s;
}

LL_TYPE_INSTANCE_HOOK(
    ActorRenderProbeHook,
    ll::memory::HookPriority::Normal,
    ActorRenderDispatcher,
    static_cast<ActorRenderFn>(&ActorRenderDispatcher::render),
    void,
    BaseActorRenderContext& entityRenderContext,
    Actor&                  entity,
    bool                    ignoreLighting
) {
    struct Guard {
        std::string prevType;
        int         prevDepth;
        Guard(std::string const& next) : prevType(std::move(currentActorType)), prevDepth(currentActorDepth) {
            currentActorType  = next;
            currentActorDepth = prevDepth + 1;
        }
        ~Guard() {
            currentActorType  = std::move(prevType);
            currentActorDepth = prevDepth;
        }
    };
    if (thermalDumpRemaining.load(std::memory_order_relaxed) > 0) {
        Guard const guard(entity.getTypeName());
        origin(entityRenderContext, entity, ignoreLighting);
    } else {
        origin(entityRenderContext, entity, ignoreLighting);
    }
}

LL_TYPE_INSTANCE_HOOK(
    SkinnedMeshDrawProbeHook,
    ll::memory::HookPriority::Normal,
    SkinnedMesh,
    &SkinnedMesh::draw,
    void,
    ScreenContext&                        screenContext,
    dragon::RenderMetadata const&         renderMetadata,
    RenderController const*               renderController,
    uint                                  subRenderLayerIndex,
    MaterialVariants const&               materialVariants,
    ClientPBRTextureData const&           textureData,
    SortedMeshDrawList*                   sortedMeshDrawList,
    std::optional<glm::mat4x4> const&     previousActorTransform,
    std::optional<MERSUniformData> const& mersUniforms,
    ShadowContext                         shadowContext,
    bool                                  isDitheringEnabled
) {
    if (currentActorDepth > 0 && thermalDumpRemaining.load(std::memory_order_relaxed) > 0) {
        try {
            bool        shouldLog = false;
            std::string actorName = currentActorType;
            {
                std::lock_guard lock(probeMutex);
                if (thermalDumpRemaining.load(std::memory_order_relaxed) > 0
                    && dumpedActorTypes.insert(actorName).second) {
                    thermalDumpRemaining.fetch_sub(1, std::memory_order_relaxed);
                    shouldLog = true;
                }
            }
            if (shouldLog) {
                auto const q      = readMeshStats(this->mSkinnedMeshQuads.get());
                auto const t      = readMeshStats(this->mSkinnedMeshTris.get());
                pbr::ClientPbrTextureDataPod texPod{};
                std::memcpy(&texPod, &textureData, sizeof(texPod));
                logger().info(
                    "[probe-C] actor={} subLayer={} useBones={} bones={} parts={} totalVerts={} vtxCount={} "
                    "quads(valid={},vtx={},pos={},boneIds={},raw={},stride={},mask=0x{:04x},split={}) "
                    "tris(valid={},vtx={},pos={},boneIds={},raw={},stride={},mask=0x{:04x},split={}) hasColorTex={}",
                    actorName,
                    subRenderLayerIndex,
                    this->mUseBones,
                    this->mBoneMatrices.get().size(),
                    this->mSkinnedParts.get().size(),
                    this->mTotalVertices,
                    this->mVertexCount,
                    q.valid,
                    q.vtx,
                    q.pos,
                    q.boneIds,
                    q.raw,
                    q.stride,
                    q.mask,
                    q.split,
                    t.valid,
                    t.vtx,
                    t.pos,
                    t.boneIds,
                    t.raw,
                    t.stride,
                    t.mask,
                    t.split,
                    texPod.color != nullptr
                );
            }
        } catch (...) {}
    }
    origin(
        screenContext,
        renderMetadata,
        renderController,
        subRenderLayerIndex,
        materialVariants,
        textureData,
        sortedMeshDrawList,
        previousActorTransform,
        mersUniforms,
        shadowContext,
        isDitheringEnabled
    );
}

void registerClientCommands(CommandRegistry* registry) {
    if (!registry) return;
    auto& command            = ll::command::CommandRegistrar::getClientInstance().getOrCreateCommand(
        "taczprobe",
        "Run TACZ A/B2/C scope renderer probes",
        CommandPermissionLevel::Any,
        CommandFlagValue::NotCheat | CommandFlagValue::SyncLocal
    );
    command.overload().text("all").execute([](CommandOrigin const&, CommandOutput& output) {
        dumpVanillaStencilMaterials();
        stencilInfoDumped.store(true, std::memory_order_relaxed);
        bgfxDumpRequested.store(true, std::memory_order_release);
        {
            std::lock_guard lock(probeMutex);
            dumpedActorTypes.clear();
            thermalDumpRemaining.store(8, std::memory_order_relaxed);
        }
        output.success("[TACZ] Armed all probes (A stencil info dumped, B2 next frame, C next 8 actors) in log");
    });
    command.overload().text("bgfx").execute([](CommandOrigin const&, CommandOutput& output) {
        bgfxDumpRequested.store(true, std::memory_order_release);
        output.success("[TACZ] Probe B2 (bgfx submit) armed for next frame");
    });
    command.overload().text("thermal").execute([](CommandOrigin const&, CommandOutput& output) {
        std::lock_guard lock(probeMutex);
        dumpedActorTypes.clear();
        thermalDumpRemaining.store(8, std::memory_order_relaxed);
        output.success("[TACZ] Probe C (SkinnedMesh thermal capture) armed for next 8 actor types");
    });
    command.overload().text("stencil").text("info").execute([](CommandOrigin const&, CommandOutput& output) {
        dumpVanillaStencilMaterials();
        stencilInfoDumped.store(true, std::memory_order_relaxed);
        output.success("[TACZ] Probe A vanilla stencil material descriptors written to log");
    });
    command.overload().text("stencil").text("on").execute([](CommandOrigin const&, CommandOutput& output) {
        stencilTestLoggedLighting.store(-1, std::memory_order_relaxed);
        stencilTestEnabled.store(true, std::memory_order_release);
        output.success(
            "[TACZ] Probe A live stencil test ON (0.12 cyan square=PASS, 0.24 cyan=IGNORED, none=FAIL; disable with /taczprobe stencil off)"
        );
    });
    command.overload().text("stencil").text("off").execute([](CommandOrigin const&, CommandOutput& output) {
        stencilTestEnabled.store(false, std::memory_order_release);
        output.success("[TACZ] Probe A live stencil test OFF");
    });
    logger().info("[taczprobe] Registered /taczprobe client command");
}

} // namespace

void enable() {
    auto& bus = ll::event::EventBus::getInstance();
    if (!clientCommandListener) {
        clientCommandListener = bus.emplaceListener<ll::event::ClientCommandRegisterEvent>(
            [](ll::event::ClientCommandRegisterEvent& event) { registerClientCommands(&event.commandRegistry()); },
            ll::event::EventPriority::Low
        );
    }
    if (auto registry = ll::service::getCommandRegistry(true)) {
        registerClientCommands(&*registry);
    }
    if (!bgfxSubmitHooked) bgfxSubmitHooked = BgfxD3D12SubmitProbeHook::hook() == 0;
    if (!actorRenderHooked) actorRenderHooked = ActorRenderProbeHook::hook() == 0;
    if (!skinnedDrawHooked) skinnedDrawHooked = SkinnedMeshDrawProbeHook::hook() == 0;
    logger().info(
        "[probe] enabled bgfxSubmitHook={} actorRenderHook={} skinnedDrawHook={}",
        bgfxSubmitHooked,
        actorRenderHooked,
        skinnedDrawHooked
    );
}

void disable() {
    stencilTestEnabled.store(false, std::memory_order_release);
    if (skinnedDrawHooked) SkinnedMeshDrawProbeHook::unhook();
    skinnedDrawHooked = false;
    if (actorRenderHooked) ActorRenderProbeHook::unhook();
    actorRenderHooked = false;
    if (bgfxSubmitHooked) BgfxD3D12SubmitProbeHook::unhook();
    bgfxSubmitHooked = false;
    if (clientCommandListener) {
        ll::event::EventBus::getInstance().removeListener(clientCommandListener);
        clientCommandListener = nullptr;
    }
    std::lock_guard lock(probeMutex);
    probeStencilState.reset();
    dumpedActorTypes.clear();
}

void releaseWorld() {
    std::lock_guard lock(probeMutex);
    probeStencilState.reset();
    stencilInfoDumped.store(false, std::memory_order_relaxed);
    stencilTestLoggedLighting.store(-1, std::memory_order_relaxed);
    bgfxDumpedModesMask.store(0, std::memory_order_relaxed);
    bgfxDumpRequested.store(true, std::memory_order_release);
    dumpedActorTypes.clear();
    thermalDumpRemaining.store(8, std::memory_order_relaxed);
}

void onLightingMode(int lighting) {
    currentLightingMode.store(lighting, std::memory_order_relaxed);
    if (!stencilInfoDumped.exchange(true, std::memory_order_acq_rel)) {
        dumpVanillaStencilMaterials();
    }
    if (lighting >= 0 && lighting <= 2) {
        uint8_t const bit = static_cast<uint8_t>(1u << lighting);
        if ((bgfxDumpedModesMask.fetch_or(bit, std::memory_order_acq_rel) & bit) == 0) {
            bgfxDumpRequested.store(true, std::memory_order_release);
        }
    }
}

void drawFirstPersonStencilTest(BaseActorRenderContext& context, int lighting) {
    onLightingMode(lighting);
    if (!stencilTestEnabled.load(std::memory_order_relaxed) || lighting == 1) return;

    std::lock_guard lock(probeMutex);
    if (!ensureProbeStencilState(context, lighting)) return;
    if (!probeStencilState.writeMat || !probeStencilState.testMat || !probeStencilState.clearMat
        || !probeStencilState.smallQuad || !probeStencilState.bigQuad
        || std::holds_alternative<std::monostate>(probeStencilState.whiteTex)) {
        return;
    }

    auto& screen = context.mScreenContext;
    auto  wRef   = screen.camera.worldMatrixStack->push(false);
    auto  vRef   = screen.camera.viewMatrixStack->push(false);
    auto  pRef   = screen.camera.projectionMatrixStack->push(false);
    wRef.stack->_isDirty = true;
    vRef.stack->_isDirty = true;
    pRef.stack->_isDirty = true;
    wRef.mat->_m         = glm::mat4(1.0f);
    vRef.mat->_m         = glm::mat4(1.0f);
    pRef.mat->_m         = glm::mat4(1.0f);

    ShaderColor& sc         = screen.currentShaderColor;
    mce::Color const prevC  = sc.color;
    bool const       prevD  = sc.dirty;
    sc.color                = mce::Color{1.0f, 1.0f, 1.0f, 1.0f};
    sc.dirty                = true;

    std::optional<model::hole::SingleBlockScope> sbScope;
    if (probeStencilState.parentName == "moving_renderer_alphatest") {
        sbScope.emplace(screen.isDrawingMovingBlock, screen.isAlphaMaskedTintEnabled);
    }

    try {
        probeStencilState.smallQuad->renderMesh(
            screen,
            *probeStencilState.writeMat,
            probeStencilState.whiteTex,
            0,
            4,
            OffscreenCaptureDescription{},
            nullptr
        );
        probeStencilState.bigQuad->renderMesh(
            screen,
            *probeStencilState.testMat,
            probeStencilState.whiteTex,
            0,
            4,
            OffscreenCaptureDescription{},
            nullptr
        );
        probeStencilState.bigQuad->renderMesh(
            screen,
            *probeStencilState.clearMat,
            probeStencilState.whiteTex,
            0,
            4,
            OffscreenCaptureDescription{},
            nullptr
        );
    } catch (...) {
        sc.color = prevC;
        sc.dirty = true;
        popStack(pRef);
        popStack(vRef);
        popStack(wRef);
        throw;
    }

    sc.color = prevC;
    sc.dirty = prevD;
    popStack(pRef);
    popStack(vRef);
    popStack(wRef);

    if (stencilTestLoggedLighting.exchange(lighting, std::memory_order_acq_rel) != lighting) {
        logger().info(
            "[probe-A] live-test drew lighting={} parent={} (small 0.12 cyan=PASS, large 0.24 cyan=STENCIL_IGNORED, none=STENCIL_FAIL)",
            lighting,
            probeStencilState.parentName
        );
    }
}

} // namespace tacz::client::scopeprobe
