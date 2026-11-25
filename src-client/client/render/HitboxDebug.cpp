#include "client/render/HitboxDebug.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <memory>
#include <mutex>
#include <optional>
#include <sstream>
#include <string>
#include <unordered_set>
#include <variant>
#include <vector>

#include <glm/glm.hpp>

#include "ll/api/mod/Mod.h"
#include "ll/api/mod/ModManagerRegistry.h"
#include "ll/api/network/packet/Packet.h"
#include "mc/client/game/IClientInstance.h"
#include "mc/client/gui/screens/ScreenContext.h"
#include "mc/client/options/IOptionRegistry.h"
#include "mc/client/player/LocalPlayer.h"
#include "mc/client/renderer/BaseActorRenderContext.h"
#include "mc/client/renderer/RenderMaterialGroup.h"
#include "mc/client/renderer/SupplementaryFieldAutoGenerationMode.h"
#include "mc/client/renderer/Tessellator.h"
#include "mc/client/renderer/TextureGroup.h"
#include "mc/deps/core/math/Color.h"
#include "mc/deps/core/math/Matrix.h"
#include "mc/deps/core/math/Vec3.h"
#include "mc/deps/core/renderer/RenderMaterialInfo.h"
#include "mc/deps/core/resource/ResourceLocation.h"
#include "mc/deps/core/string/HashedString.h"
#include "mc/deps/core_graphics/enums/PrimitiveMode.h"
#include "mc/deps/minecraft_renderer/renderer/MaterialPtr.h"
#include "mc/deps/minecraft_renderer/renderer/Mesh.h"
#include "mc/deps/minecraft_renderer/renderer/TexturePtr.h"
#include "mc/deps/minecraft_renderer/resources/ClientTexture.h"
#include "mc/deps/minecraft_renderer/resources/OffscreenCaptureDescription.h"
#include "mc/deps/minecraft_renderer/resources/ServerTexture.h"
#include "mc/deps/renderer/Camera.h"
#include "mc/deps/renderer/MatrixStack.h"
#include "mc/deps/renderer/ShaderColor.h"
#include "mc/world/actor/Actor.h"
#include "mc/world/actor/ActorCategory.h"
#include "mc/world/actor/player/Player.h"
#include "mc/world/level/Level.h"
#include "mc/world/phys/AABB.h"

#include "client/gameplay/ClientShooter.h"
#include "mod/TaczMod.h"
#include "model/HitboxDebug.h"
#include "model/RenderResourceKey.h"
#include "net/BulletDebugHitPacket.h"

namespace tacz::client::hitboxdebug {
namespace {

using TextureVariant = std::variant<std::monostate, mce::TexturePtr, mce::ClientTexture, mce::ServerTexture>;

struct MatrixScope {
    MatrixStack::MatrixStackRef ref;
    explicit MatrixScope(MatrixStack& s) : ref(s.push(false)) { ref.stack->_isDirty = true; }
    ~MatrixScope() {
        if (ref.stack && !ref.stack->stack->empty()) {
            ref.stack->_isDirty = true;
            if (ref.stack->sortOrigin->has_value()
                && (ref.stack->stack->size() - 1) <= ref.stack->sortOrigin->value()) {
                ref.stack->sortOrigin->reset();
            }
            ref.stack->stack->pop_back();
        }
        ref.mat   = nullptr;
        ref.stack = nullptr;
    }
};

struct RestoreColor {
    ShaderColor& shader;
    mce::Color   previous;
    ~RestoreColor() {
        shader.color = previous;
        shader.dirty = true;
    }
};

struct State {
    std::mutex                             mutex;
    bool                                   enabled         = false;
    bool                                   lamiumChecked   = false;
    bool                                   lamiumPresent   = false;
    int                                    pollTickCounter = 0;
    std::filesystem::path                  settingsPath;
    std::filesystem::file_time_type        lastMtime{};
    bool                                   hasMtime = false;
    model::hitboxdebug::LamiumOverlayState overlay;
    model::hitboxdebug::HitMarkerPool      pool;

    model::RenderResourceKey        resourceKey{};
    std::optional<mce::MaterialPtr> lineMaterial;
    std::optional<mce::MaterialPtr> solidMaterial;
};

// Intentionally leaked across process teardown so static destruction never races game/GL resources.
State& state = *new State;

int64_t nowMs() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(
               std::chrono::steady_clock::now().time_since_epoch()
    )
        .count();
}

bool validMaterial(mce::MaterialPtr const& mat) {
    return mat.mRenderMaterialInfoPtr && mat.mRenderMaterialInfoPtr->mPtr.get();
}

void ensureSettingsPathLocked() {
    if (!state.settingsPath.empty()) return;
    auto const modDir  = TaczMod::getInstance().getSelf().getModDir();
    state.settingsPath = modDir.parent_path() / "Lamium" / "config" / "settings.json";
}

void pollLamiumLocked(bool force) {
    if (!state.enabled) return;
    if (!force && (state.pollTickCounter++ % 5) != 0) return;

    if (!state.lamiumChecked) {
        state.lamiumPresent = ll::mod::ModManagerRegistry::getInstance().hasMod("Lamium");
        state.lamiumChecked = true;
        if (state.lamiumPresent) {
            ensureSettingsPathLocked();
        }
    }
    if (!state.lamiumPresent) {
        state.overlay = {};
        state.pool.clear();
        return;
    }

    ensureSettingsPathLocked();
    std::error_code ec;
    if (!std::filesystem::exists(state.settingsPath, ec) || ec) {
        state.overlay  = {};
        state.hasMtime = false;
        state.pool.clear();
        return;
    }
    auto const mtime = std::filesystem::last_write_time(state.settingsPath, ec);
    if (ec) return;
    if (!force && state.hasMtime && mtime == state.lastMtime) {
        return;
    }

    std::ifstream in(state.settingsPath, std::ios::binary);
    if (!in) return;
    std::ostringstream ss;
    ss << in.rdbuf();
    // Ignore transient partial writes while keeping the prior state until the file finishes writing.
    auto parsed = model::hitboxdebug::parseLamiumSettingsJson(ss.str());
    if (!parsed) return;

    state.lastMtime      = mtime;
    state.hasMtime       = true;
    bool const turnedOff = state.overlay.hitboxes && !parsed->hitboxes;
    state.overlay        = *parsed;
    if (turnedOff || !state.overlay.hitboxes) {
        state.pool.clear();
    }
}

void ensureMaterialsLocked(model::RenderResourceKey const& key) {
    if (state.resourceKey != key) {
        state.resourceKey = key;
        state.lineMaterial.reset();
        state.solidMaterial.reset();
    }
    if (!state.lineMaterial) {
        mce::MaterialPtr candidate(mce::RenderMaterialGroup::common(), HashedString{"debug"});
        if (validMaterial(candidate)) {
            state.lineMaterial.emplace(std::move(candidate));
        }
    }
    if (!state.solidMaterial) {
        mce::MaterialPtr candidate(
            mce::RenderMaterialGroup::common(),
            HashedString{"name_tag_depth_tested_with_backface"}
        );
        if (validMaterial(candidate)) {
            state.solidMaterial.emplace(std::move(candidate));
        }
    }
}

void drawColorBatch(
    ScreenContext&                screen,
    mce::MaterialPtr const&       material,
    mce::PrimitiveMode            mode,
    std::vector<glm::vec3> const& vertices,
    glm::vec4 const&              color,
    char const*                   label
) {
    if (vertices.empty()) return;
    TextureVariant const emptyTexture{std::monostate{}};
    Tessellator          batch(screen.tessellator.mBufferResourceService);
    batch.begin({}, mode, static_cast<int>(vertices.size()), false);
    for (auto const& v : vertices) {
        batch.color(color.r, color.g, color.b, color.a);
        batch.vertex(v.x, v.y, v.z);
    }
    auto mesh = batch.end(Tessellator::UploadMode::Buffered, label, SupplementaryFieldAutoGenerationMode{});
    if (mesh.isValid()) {
        mesh.renderMesh(
            screen,
            material,
            emptyTexture,
            0,
            static_cast<uint>(vertices.size()),
            OffscreenCaptureDescription{},
            nullptr
        );
    }
}

void drawPositionBatch(
    ScreenContext&             screen,
    mce::MaterialPtr const&    material,
    mce::PrimitiveMode         mode,
    std::vector<glm::vec3> const& vertices,
    char const*                label
) {
    if (vertices.empty()) return;
    TextureVariant const emptyTexture{std::monostate{}};
    Tessellator          batch(screen.tessellator.mBufferResourceService);
    batch.begin({}, mode, static_cast<int>(vertices.size()), false);
    for (auto const& v : vertices) {
        batch.vertex(v.x, v.y, v.z);
    }
    auto mesh = batch.end(Tessellator::UploadMode::Buffered, label, SupplementaryFieldAutoGenerationMode{});
    if (mesh.isValid()) {
        mesh.renderMesh(
            screen,
            material,
            emptyTexture,
            0,
            static_cast<uint>(vertices.size()),
            OffscreenCaptureDescription{},
            nullptr
        );
    }
}

class DebugHitHandler final : public ll::network::PacketHandlerBase<DebugHitHandler, net::BulletDebugHitPacket> {
public:
    void handlePacket(
        NetworkIdentifier const&,
        NetEventCallback&,
        ll::network::PacketSide          side,
        net::BulletDebugHitPacket const& packet
    ) const {
        if (side != ll::network::PacketSide::Client || !packet.message) return;
        std::lock_guard lock(state.mutex);
        if (!state.enabled || !state.lamiumPresent || !state.overlay.hitboxes) return;
        int64_t const t = nowMs();
        state.pool.add(
            model::hitboxdebug::HitMarker{
                packet.message->dimension,
                packet.message->pos,
                packet.message->entityHit,
                packet.message->headshot,
                t
            },
            t
        );
    }
};

} // namespace

void enable() {
    std::lock_guard lock(state.mutex);
    state.enabled         = true;
    state.lamiumChecked   = false;
    state.lamiumPresent   = false;
    state.pollTickCounter = 0;
    state.hasMtime        = false;
    state.overlay         = {};
    state.pool.clear();
    state.lineMaterial.reset();
    state.solidMaterial.reset();
    state.resourceKey = {};
}

void disable() {
    std::lock_guard lock(state.mutex);
    state.enabled = false;
    state.overlay = {};
    state.pool.clear();
    state.lineMaterial.reset();
    state.solidMaterial.reset();
    state.resourceKey = {};
}

void clear() {
    std::lock_guard lock(state.mutex);
    state.pool.clear();
    state.lineMaterial.reset();
    state.solidMaterial.reset();
    state.resourceKey = {};
}

void tick() {
    std::lock_guard lock(state.mutex);
    pollLamiumLocked(false);
    state.pool.prune(nowMs());
}

void draw(LevelRendererPlayer&, BaseActorRenderContext& context) {
    auto const world  = shooter::worldToken();
    auto&      client = context.mClientInstance;
    if (!world || !context.mImpl || !shooter::ownsClient(&client)) return;

    auto* local = client.getLocalPlayer();
    if (!local) return;

    auto& screen   = context.mScreenContext;
    auto& stack    = screen.camera.worldMatrixStack.get();
    auto  textures = client.getTextureGroup();
    auto  buffers  = screen.tessellator.mBufferResourceService.lock();
    if (!textures || !buffers || stack.stack->empty()) return;

    model::RenderResourceKey const key{
        world,
        reinterpret_cast<uintptr_t>(&client),
        reinterpret_cast<uintptr_t>(textures.get()),
        reinterpret_cast<uintptr_t>(buffers.get()),
        0,
        0
    };

    bool                                       active  = false;
    double                                     maxDist = 64.0;
    std::optional<mce::MaterialPtr>            lineMat;
    std::optional<mce::MaterialPtr>            solidMat;
    std::vector<model::hitboxdebug::HitMarker> markersCopy;

    int64_t const t = nowMs();
    {
        std::lock_guard lock(state.mutex);
        if (!state.enabled) return;
        if (!state.lamiumChecked) {
            pollLamiumLocked(true);
        }
        if (!state.lamiumPresent || !state.overlay.hitboxes) return;
        active  = true;
        maxDist = state.overlay.hitboxDistance;
        state.pool.prune(t);
        ensureMaterialsLocked(key);
        lineMat  = state.lineMaterial;
        solidMat = state.solidMaterial;
        markersCopy.assign(state.pool.markers.begin(), state.pool.markers.end());
    }
    if (!active) return;

    int const        localDim      = local->getDimensionId();
    bool const       isFirstPerson = client.getOptions().getPlayerViewPerspective() == 0;
    Vec3 const       camRaw        = context.mImpl->mCameraPosition.get();
    glm::dvec3 const camPos{camRaw.x, camRaw.y, camRaw.z};
    float const      frameAlpha = context.mFrameAlpha;
    double const     maxDistSq  = maxDist * maxDist;

    // Pass 1: Gold headshot wireframes around living mobs and players.
    std::vector<glm::vec3>      headshotLines;
    std::unordered_set<Actor*>  seenActors;
    std::vector<Actor*>         candidates;

    auto& level      = local->getLevel();
    auto  runtimeVec = level.getRuntimeActorList();
    candidates.reserve(runtimeVec.size() + 8);
    for (Actor* actor : runtimeVec) {
        if (actor && seenActors.insert(actor).second) {
            candidates.push_back(actor);
        }
    }
    level.forEachPlayer([&](Player& p) {
        Actor* actor = &p;
        if (seenActors.insert(actor).second) {
            candidates.push_back(actor);
        }
        return true;
    });

    for (Actor* actor : candidates) {
        if (!actor || actor->mRemoved || actor->getDimensionId() != localDim) continue;
        if (isFirstPerson && actor == local) continue;
        if (!actor->isAlive() || actor->isDead() || actor->isSpectator()) continue;
        bool const isPlayer = actor->isPlayer();
        if (!isPlayer && !actor->hasCategory(ActorCategory::Mob)) continue;

        Vec3 const       rawPos    = actor->getPosition();
        Vec3 const       interpPos = actor->getInterpolatedPosition(frameAlpha);
        glm::dvec3 const interpDelta{
            double(interpPos.x) - double(rawPos.x),
            double(interpPos.y) - double(rawPos.y),
            double(interpPos.z) - double(rawPos.z)
        };
        glm::dvec3 const worldActorPos{interpPos.x, interpPos.y, interpPos.z};
        glm::dvec3 const camDelta = worldActorPos - camPos;
        if (glm::dot(camDelta, camDelta) > maxDistSq) continue;

        AABB const& aabb       = actor->getAABB();
        Vec3 const  eyeRaw     = actor->getEyePos();
        bool const  isSneaking = actor->isSneaking();
        bool const  isCrawling = isPlayer && (aabb.max.y - aabb.min.y) < 1.0f;
        // Anchor eye height to the interpolated AABB bottom so rapid vertical velocity cannot compress the box.
        double const     eyeHeight = double(eyeRaw.y) - double(aabb.min.y);
        glm::dvec3 const relMin    = glm::dvec3{aabb.min.x, aabb.min.y, aabb.min.z} + interpDelta - camPos;
        glm::dvec3 const relMax    = glm::dvec3{aabb.max.x, aabb.max.y, aabb.max.z} + interpDelta - camPos;
        double const     relEyeY   = relMin.y + eyeHeight;

        auto const box = model::hitboxdebug::computeHeadshotBox(
            relMin,
            relMax,
            relEyeY,
            isPlayer,
            isCrawling,
            isSneaking
        );
        if (!box) continue;

        glm::vec3 const inflate{0.01f, 0.0f, 0.01f};
        auto const      verts = model::hitboxdebug::boxWireframeVertices(box->min - inflate, box->max + inflate);
        headshotLines.insert(headshotLines.end(), verts.begin(), verts.end());
    }

    // Pass 2: Magenta 0.08-block hit markers (translucent fill + crisp wireframe) with fade.
    struct FadingMarker {
        glm::vec3 center;
        float     fade;
    };
    std::vector<glm::vec3>    fullSolidQuads;
    std::vector<glm::vec3>    fullHitLines;
    std::vector<FadingMarker> fadingMarkers;

    glm::vec3 const halfFill{model::hitboxdebug::HitMarkerHalfExtent};
    glm::vec3 const halfWire{model::hitboxdebug::HitMarkerWireHalfExtent};

    for (auto const& marker : markersCopy) {
        if (marker.dimension != localDim) continue;
        glm::dvec3 const relCenter = marker.pos - camPos;
        if (glm::dot(relCenter, relCenter) > maxDistSq) continue;

        float const fade = model::hitboxdebug::alphaFactor(t - marker.createdMs);
        if (fade <= 0.0f) continue;

        glm::vec3 const center{float(relCenter.x), float(relCenter.y), float(relCenter.z)};
        if (fade >= 0.999f) {
            auto const quads = model::hitboxdebug::boxSolidQuadVertices(center - halfFill, center + halfFill);
            fullSolidQuads.insert(fullSolidQuads.end(), quads.begin(), quads.end());
            auto const wire = model::hitboxdebug::boxWireframeVertices(center - halfWire, center + halfWire);
            fullHitLines.insert(fullHitLines.end(), wire.begin(), wire.end());
        } else {
            fadingMarkers.push_back({center, fade});
        }
    }

    if (headshotLines.empty() && fullSolidQuads.empty() && fullHitLines.empty() && fadingMarkers.empty()) {
        return;
    }

    glm::mat4 const   topMatrix = stack.top()._m.get();
    MatrixScope const matrixScope(stack);
    matrixScope.ref.mat->_m = topMatrix;

    RestoreColor const restoreColor{screen.currentShaderColor, screen.currentShaderColor.color};

    bool const hasLineMat  = lineMat && validMaterial(*lineMat);
    bool const hasSolidMat = solidMat && validMaterial(*solidMat);

    // Draw translucent magenta solid cubes first using name_tag_depth_tested_with_backface (Position + currentShaderColor).
    if (hasSolidMat) {
        if (!fullSolidQuads.empty()) {
            screen.currentShaderColor.color = mce::Color{
                model::hitboxdebug::HitCubeFillColor.r,
                model::hitboxdebug::HitCubeFillColor.g,
                model::hitboxdebug::HitCubeFillColor.b,
                model::hitboxdebug::HitCubeFillColor.a
            };
            screen.currentShaderColor.dirty = true;
            drawPositionBatch(
                screen,
                *solidMat,
                mce::PrimitiveMode::QuadList,
                fullSolidQuads,
                "tacz hitbox debug solids"
            );
        }
        std::vector<glm::vec3> scratchQuads;
        scratchQuads.reserve(24);
        for (auto const& fm : fadingMarkers) {
            auto const quads =
                model::hitboxdebug::boxSolidQuadVertices(fm.center - halfFill, fm.center + halfFill);
            scratchQuads.assign(quads.begin(), quads.end());
            screen.currentShaderColor.color = mce::Color{
                model::hitboxdebug::HitCubeFillColor.r,
                model::hitboxdebug::HitCubeFillColor.g,
                model::hitboxdebug::HitCubeFillColor.b,
                model::hitboxdebug::HitCubeFillColor.a * fm.fade
            };
            screen.currentShaderColor.dirty = true;
            drawPositionBatch(
                screen,
                *solidMat,
                mce::PrimitiveMode::QuadList,
                scratchQuads,
                "tacz hitbox debug solids fading"
            );
        }
    }

    // Draw wireframes with debug (Position + Color, compatible with Arke & vanilla).
    if (hasLineMat) {
        screen.currentShaderColor.color = mce::Color{1.0f, 1.0f, 1.0f, 1.0f};
        screen.currentShaderColor.dirty = true;

        if (!headshotLines.empty()) {
            drawColorBatch(
                screen,
                *lineMat,
                mce::PrimitiveMode::LineList,
                headshotLines,
                model::hitboxdebug::HeadshotWireColor,
                "tacz hitbox debug headshots"
            );
        }

        if (!fullHitLines.empty()) {
            drawColorBatch(
                screen,
                *lineMat,
                mce::PrimitiveMode::LineList,
                fullHitLines,
                model::hitboxdebug::HitCubeWireColor,
                "tacz hitbox debug hit lines"
            );
        }

        std::vector<glm::vec3> scratchLines;
        scratchLines.reserve(24);
        for (auto const& fm : fadingMarkers) {
            if (fm.fade < 0.2f) continue;
            auto const wire =
                model::hitboxdebug::boxWireframeVertices(fm.center - halfWire, fm.center + halfWire);
            scratchLines.assign(wire.begin(), wire.end());
            float const s = 0.35f + 0.65f * fm.fade;
            drawColorBatch(
                screen,
                *lineMat,
                mce::PrimitiveMode::LineList,
                scratchLines,
                glm::vec4{
                    model::hitboxdebug::HitCubeWireColor.r * s,
                    model::hitboxdebug::HitCubeWireColor.g * s,
                    model::hitboxdebug::HitCubeWireColor.b * s,
                    1.0f
                },
                "tacz hitbox debug hit lines fading"
            );
        }
    }
}

} // namespace tacz::client::hitboxdebug
