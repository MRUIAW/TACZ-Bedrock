#include "client/render/PlayerArms.h"
#include "client/render/SkinTextureSource.h"

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <memory>
#include <optional>
#include <variant>

#include <Windows.h>
#include <stb_image.h>
#include <fmt/format.h>

#include "ll/api/io/Logger.h"
#include "mc/client/game/IClientInstance.h"
#include "mc/client/player/LocalPlayer.h"
#include "mc/client/gui/screens/ScreenContext.h"
#include "mc/client/renderer/ActorShaderManager.h"
#include "mc/client/renderer/BaseActorRenderContext.h"
#include "mc/client/renderer/game/ItemInHandRenderer.h"
#include "mc/client/renderer/SupplementaryFieldAutoGenerationMode.h"
#include "mc/client/renderer/Tessellator.h"
#include "mc/client/renderer/TextureGroup.h"
#include "mc/client/renderer/blockactor/BlockActorRenderDispatcher.h"
#include "mc/client/renderer/blockactor/MovingBlockActorRenderer.h"
#include "mc/client/renderer/ptexture/LightTexture.h"
#include "mc/deps/core/file/PathView.h"
#include "mc/deps/core/image/Image.h"
#include "mc/deps/core/math/Matrix.h"
#include "mc/deps/core/math/Vec2.h"
#include "mc/deps/core/math/Vec4.h"
#include "mc/deps/core/resource/ResourceFileSystem.h"
#include "mc/deps/core/resource/ResourceLocation.h"
#include "mc/deps/core_graphics/ImageBuffer.h"
#include "mc/deps/core_graphics/TextureSetLayerType.h"
#include "mc/deps/core_graphics/enums/PrimitiveMode.h"
#include "mc/deps/minecraft_renderer/renderer/BedrockTexture.h"
#include "mc/deps/minecraft_renderer/renderer/BedrockTextureData.h"
#include "mc/deps/minecraft_renderer/renderer/MaterialPtr.h"
#include "mc/deps/minecraft_renderer/renderer/Mesh.h"
#include "mc/deps/minecraft_renderer/renderer/TexturePtr.h"
#include "mc/deps/minecraft_renderer/resources/ClientTexture.h"
#include "mc/deps/minecraft_renderer/resources/ServerTexture.h"
#include "mc/deps/minecraft_renderer/resources/OffscreenCaptureDescription.h"
#include "mc/deps/renderer/Camera.h"
#include "mc/deps/renderer/MatrixStack.h"
#include "mc/world/level/block/BlockRenderLayer.h"
#include "mc/world/level/block/BrightnessPair.h"
#include "mc/world/level/block/actor/BlockActorRendererId.h"

#include "model/PlayerArms.h"
#include "model/HeldLighting.h"
#include "client/gameplay/ClientShooter.h"
#include "mod/TaczMod.h"

namespace tacz::client::render {
namespace {
using Clock = std::chrono::steady_clock;
using Texture = std::variant<std::monostate, mce::TexturePtr, mce::ClientTexture, mce::ServerTexture>;
ll::io::Logger& logger() { return TaczMod::getInstance().getSelf().getLogger(); }
double msSince(Clock::time_point start) { return std::chrono::duration<double, std::milli>(Clock::now() - start).count(); }

struct SkinPixels {
    std::vector<uint8_t> rgba;
    uint32_t width = 0, height = 0;
    bool slim = false, fallback = false;
    char const* reason = "classic";
};

// Read the installed game's own default texture; no Mojang image is redistributed and no
// working-directory/launcher-profile path is assumed. Only used to create/replace our cached
// fallback, never when revalidating an unchanged ready native skin.
bool readDefault(SkinPixels& out) {
    std::wstring exe(32768, L'\0');
    auto length = GetModuleFileNameW(nullptr, exe.data(), static_cast<DWORD>(exe.size()));
    if (!length || length >= exe.size()) return false;
    exe.resize(length);
    auto path = std::filesystem::path(exe).parent_path() / "data" / "skin_packs" / "vanilla"
        / (out.slim ? "alex.png" : "steve.png");
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    if (!file) return false;
    auto size = file.tellg();
    if (size <= 0 || size > 4 * 1024 * 1024) return false;
    std::vector<unsigned char> png(static_cast<size_t>(size));
    file.seekg(0);
    if (!file.read(reinterpret_cast<char*>(png.data()), static_cast<std::streamsize>(png.size()))) return false;
    int w = 0, h = 0, channels = 0;
    auto* decoded = stbi_load_from_memory(png.data(), static_cast<int>(png.size()), &w, &h, &channels, 4);
    if (!decoded) return false;
    if ((w != 64 && w != 128) || h != w) { stbi_image_free(decoded); return false; }
    out.width = static_cast<uint32_t>(w);
    out.height = static_cast<uint32_t>(h);
    out.rgba.assign(decoded, decoded + size_t(w) * h * 4);
    stbi_image_free(decoded);
    out.fallback = true;
    return true;
}

struct ArmCache {
    std::array<std::optional<mce::Mesh>, 4> meshes; // left base/sleeve, right base/sleeve
    std::array<std::optional<mce::MaterialPtr>, 2> materials; // opaque base / blended sleeve
    Texture texture;
    std::unique_ptr<ResourceLocation> location;
    std::weak_ptr<mce::TextureGroup> owner;
    bool textureReady = false;
    std::optional<int> dimension;
    std::optional<bool> meshSlim;
    glm::uvec2 meshTextureSize{0, 0};
    uint64_t hash = 0;
    bool slim = false, fallback = false, defaultSlim = false;
    uint32_t width = 0;
    bool missingLogged = false;
    bool materialLogged = false;
    size_t frames = 0, builds = 0, draws = 0;
    double totalMs = 0, probeMs = 0, buildMs = 0, drawMs = 0, maxMs = 0;
};
// Same deliberate process-exit leak as GunRenderer; release is explicit BEFORE teardown.
auto& cache = *new std::unique_ptr<ArmCache>;
uint64_t skinSerial = 0;

void dropTexture(ArmCache& a) {
    a.texture = {};
    a.textureReady = false;
    if (a.location) {
        if (auto owner = a.owner.lock()) owner->unloadTexture(*a.location, false);
        a.location.reset();
    }
    a.owner.reset();
}

void ensureArmMeshes(ScreenContext& screen, ArmCache& a, glm::uvec2 textureSize) {
    bool valid = std::all_of(a.meshes.begin(), a.meshes.end(), [](auto const& mesh) { return mesh && mesh->isValid(); });
    if (a.meshSlim == a.slim && a.meshTextureSize == textureSize && valid) return;
    auto start = Clock::now();
    for (int side = 0; side < 2; ++side) for (int layer = 0; layer < 2; ++layer) {
        auto vertices = model::playerArmVertices(side == 0 ? model::Arm::Left : model::Arm::Right,
            a.slim, layer != 0, textureSize);
        Tessellator batch(screen.tessellator.mBufferResourceService);
        batch.begin({}, mce::PrimitiveMode::QuadList, 24, false);
        batch.color(1, 1, 1, 1);
        for (auto const& vertex : vertices) {
            batch.mNextUV[0] = vertex.uv;
            batch.mNextUV[1] = glm::vec2{1, 1};
            batch.mNextNormal = glm::vec4(vertex.normal, 0);
            batch.vertex(vertex.pos.x, vertex.pos.y, vertex.pos.z);
        }
        a.meshes[side * 2 + layer].emplace(batch.end(Tessellator::UploadMode::Buffered,
            "tacz player arm", SupplementaryFieldAutoGenerationMode{}));
        ++a.builds;
    }
    a.meshSlim = a.slim;
    a.meshTextureSize = textureSize;
    a.buildMs += msSince(start);
}

void prepareDefault(ScreenContext& screen, IClientInstance& client, bool slim,
    uint64_t world, uint64_t resourceSerial) {
    auto& a = *cache;
    SkinPixels skin;
    skin.slim = slim;
    a.slim = slim;
    if (a.textureReady && a.location && a.fallback && a.defaultSlim == skin.slim) {
        ensureArmMeshes(screen, a, {a.width, a.width});
        return; // unchanged fallback needs neither PNG I/O nor another upload
    }
    if (skin.rgba.empty() && !readDefault(skin)) {
        // Keep an already prepared default alive if disk access fails transiently.
        // Its mesh width must continue to match that default's layout.
        if (a.textureReady && a.fallback && a.location) {
            a.slim = a.defaultSlim;
            ensureArmMeshes(screen, a, {a.width, a.width});
            return;
        }
        // Do not retain a previous user's skin if both current and default are unavailable.
        dropTexture(a);
        if (!a.missingLogged) logger().warn("[arm-gpu] skin/default unavailable; arms deferred ({})", skin.reason);
        a.missingLogged = true;
        return;
    }
    model::makeArmSkinBaseOpaque(skin.rgba, skin.width, skin.height);
    auto hash = model::armSkinHash(skin.rgba);
    bool same = a.location && hash == a.hash && skin.width == a.width
        && skin.slim == a.defaultSlim && a.fallback;
    if (same) { ensureArmMeshes(screen, a, {a.width, a.width}); return; }
    a.frames = a.builds = a.draws = 0;
    a.totalMs = a.probeMs = a.buildMs = a.drawMs = a.maxMs = 0;
    auto start = Clock::now();
    auto group = client.getTextureGroup(); // already authorized by the caller's resource key
    if (!group) {
        if (a.textureReady && a.fallback) {
            a.slim = a.defaultSlim;
            ensureArmMeshes(screen, a, {a.width, a.width});
        }
        return;
    }
    auto location = std::make_unique<ResourceLocation>(Core::PathView(fmt::format(
        "tacz/runtime/{}/{}/arms/{}", world, resourceSerial, ++skinSerial)), ResourceFileSystem::Raw);
    mce::Image image(skin.width, skin.height, mce::ImageFormat::RGBA8Unorm, mce::ImageUsage::SRGB);
    image.mAlphaUsage = mce::AlphaUsage::Transparent;
    image.setRawImage(mce::Blob(skin.rgba.data(), skin.rgba.size()));
    auto& texture = group->uploadTexture(*location, cg::ImageBuffer(std::move(image)));
    Texture replacement = mce::TexturePtr(texture, *location, cg::TextureSetLayerType::Color);
    // Publish the replacement only after construction succeeds. Keep a ready
    // default available throughout PNG I/O, group lookup and upload.
    dropTexture(a);
    a.texture = std::move(replacement);
    a.location = std::move(location);
    a.owner = group;
    a.hash = hash;
    a.width = skin.width;
    a.slim = skin.slim;
    a.defaultSlim = skin.slim;
    a.fallback = skin.fallback;
    a.textureReady = true;
    a.missingLogged = false;
    a.buildMs += msSince(start);
    ensureArmMeshes(screen, a, {skin.width, skin.height});
}

void pop(MatrixStack::MatrixStackRef& ref) {
    ref.stack->_isDirty = true;
    if (ref.stack->sortOrigin->has_value() && ref.stack->stack->size() - 1 <= ref.stack->sortOrigin->value())
        ref.stack->sortOrigin->reset();
    ref.stack->stack->pop_back();
    ref.mat = nullptr;
    ref.stack = nullptr;
}
} // namespace

void releasePlayerArms(char const* reason) {
    clearSkinTextureSource();
    if (!cache) return;
    for (auto& mesh : cache->meshes) mesh.reset();
    dropTexture(*cache);
    cache.reset();
    logger().info("[arm-gpu] release reason={}", reason);
}

size_t drawPlayerArms(ScreenContext& screen, IClientInstance& client, LocalPlayer& player,
    ItemInHandRenderer& renderer, BaseActorRenderContext& context,
    model::GeoModel const& geo, ArmPaths const& paths, model::BoneFrame const& frame,
    uint64_t world, uint64_t resourceSerial, int lighting) {
    if (!world || world != shooter::worldToken() || !shooter::ownsClient(&client)
        || client.getLocalPlayer() != &player) return 0;
    if (paths[0].empty() && paths[1].empty()) return 0;
    auto start = Clock::now();
    if (!cache) cache = std::make_unique<ArmCache>();
    auto dimension = static_cast<int>(player.getDimensionId());
    if (cache->dimension && *cache->dimension != dimension) {
        releasePlayerArms("dimension change");
        cache = std::make_unique<ArmCache>();
    }
    cache->dimension = dimension;
    // Prepare the fallback before native selection, so a later publication gate
    // can switch to a ready default without removing the previous GPU texture.
    if (!cache->textureReady) prepareDefault(screen, client, false, world, resourceSerial);
    auto probeStart = Clock::now();
    // Borrow cached metadata; release all engine ownership after this synchronous
    // draw, including early returns and exceptions.
    struct ReleaseSkin { ~ReleaseSkin() { releaseRenderSkinTexture(); } } releaseSkin;
    RenderSkinTexture const* selectedSource;
    {
        auto evaluationStart = Clock::now();
        struct EvaluationTimer {
            Clock::time_point start;
            ~EvaluationTimer() { recordSkinEvaluationCallSite(msSince(start)); }
        } timer{evaluationStart};
        selectedSource = &findRenderSkinTexture(client, player);
        diagnoseArmSkin(*selectedSource, world);
    }
    auto const& source = *selectedSource;
    auto& a = *cache;
    Texture nativeTexture;
    if (source.texture) {
        nativeTexture = *source.handle;
        a.slim = source.slim;
        ensureArmMeshes(screen, a, {source.width, source.height});
    } else prepareDefault(screen, client, source.slim, world, resourceSerial);
    auto const& selectedTexture = source.texture ? nativeTexture : a.texture;
    if (a.frames < 120) a.probeMs += msSince(probeStart);
    if (!source.texture && !a.textureReady) return 0;
    auto* light = client.getLightTexture();
    if (!light) return 0;
    for (int layer=0;layer<2;++layer) if (!a.materials[layer]) {
        auto* selected=model::heldMaterial(renderer,lighting,layer!=0,[&](bool blend) -> mce::MaterialPtr const* {
            auto& dispatch=client.getBlockEntityRenderDispatcher();
            auto* moving=static_cast<MovingBlockActorRenderer*>(dispatch.mRenderers.get()[BlockActorRendererId::MovingBlock].get());
            if (!moving) return nullptr;
            auto renderLayer=blend ? BlockRenderLayer::RenderlayerBlend : BlockRenderLayer::RenderlayerAlphatest;
            return &moving->mBlockMaterials[static_cast<int>(renderLayer)].get();
        });
        if (!selected) return 0;
        a.materials[layer].emplace(*selected);
    }
    if (!a.materialLogged) {
        logger().info("[arm-gpu] materials baseValid={} sleeveValid={} (alphatest base / blended sleeve)",
            static_cast<bool>(a.materials[0]->mRenderMaterialInfoPtr),
            static_cast<bool>(a.materials[1]->mRenderMaterialInfoPtr));
        a.materialLogged = true;
    }
    // Muzzle effects deliberately set fullbright constants before this draw.
    // Re-sample the player, even when the skin/pose meshes were cached.
    model::setupHeldLighting(renderer,screen,context,player);
    auto drawStart = Clock::now();
    size_t drawCalls=0;
    for (int side = 0; side < 2; ++side) {
        auto transform = model::playerArmTransformFromFrame(geo, paths[side], frame);
        if (!transform) continue;
        auto worldMatrix = screen.camera.worldMatrixStack->push(false);
        worldMatrix.stack->_isDirty = true;
        worldMatrix.mat->_m = worldMatrix.mat->_m.get() * *transform;
        try {
            for (int layer = 0; layer < 2; ++layer) {
                auto const& mat = a.materials[layer];
                auto const& mesh = a.meshes[side * 2 + layer];
                if (!mat || !mat->mRenderMaterialInfoPtr || !mesh || !mesh->isValid()) continue;
                mesh->renderMesh(screen, *mat, selectedTexture, 0, 24, OffscreenCaptureDescription{}, nullptr);
                ++a.draws;
                ++drawCalls;
            }
        } catch (...) { pop(worldMatrix); throw; } // stack ownership, not exception suppression
        pop(worldMatrix);
    }
    if (a.frames < 120) {
        a.drawMs += msSince(drawStart);
        double elapsed = msSince(start);
        a.totalMs += elapsed;
        a.maxMs = std::max(a.maxMs, elapsed);
        if (++a.frames == 120) logger().info(
            "[arm-perf] rtx={} 120 frames: CPU totalMean={:.3f} max={:.3f} probeMean={:.3f} buildUploadTotal={:.3f} matrixDrawMean={:.3f} ms builds={} draws={} gpu-not-timed",
            lighting==1, a.totalMs / 120, a.maxMs, a.probeMs / 120, a.buildMs, a.drawMs / 120, a.builds, a.draws);
    }
    return drawCalls;
}

} // namespace tacz::client::render
