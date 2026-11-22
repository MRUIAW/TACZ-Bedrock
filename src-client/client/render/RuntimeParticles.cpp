#include "client/render/RuntimeParticles.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <map>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <vector>

#include <stb_image.h>

#include "mc/client/game/IClientInstance.h"
#include "mc/client/game/IMinecraftGame.h"
#include "mc/client/multiplayer/ClientLevel.h"
#include "mc/client/particlesystem/particle/ParticleEffect.h"
#include "mc/client/particlesystem/particle/ParticleEffectComponentRegistry.h"
#include "mc/client/particlesystem/particle/ParticleEffectData_Legacy.h"
#include "mc/client/particlesystem/particle/ParticleEffectGroup.h"
#include "mc/client/particlesystem/particle/ParticleEffectInfo.h"
#include "mc/client/particlesystem/particle/ParticleSystemEngine.h"
#include "mc/client/particlesystem/particle/components/EmitterInitialComponentBase.h"
#include "mc/client/particlesystem/particle/components/EmitterLifetimeComponentBase.h"
#include "mc/client/particlesystem/particle/components/EmitterRateComponentBase.h"
#include "mc/client/particlesystem/particle/components/EmitterShapeComponentBase.h"
#include "mc/client/particlesystem/particle/components/ParticleAppearanceComponentBase.h"
#include "mc/client/particlesystem/particle/components/ParticleInitialComponentBase.h"
#include "mc/client/particlesystem/particle/components/ParticleLifetimeComponentBase.h"
#include "mc/client/particlesystem/particle/components/ParticleMotionComponentBase.h"
#include "mc/client/particlesystem/particle/curves/ParticleCurveBase.h"
#include "mc/client/particlesystem/particle/events/ParticleEventNode.h"
#include "mc/client/renderer/TextureGroup.h"
#include "mc/client/renderer/game/LevelRenderer.h"
#include "mc/common/Globals.h"
#include "mc/deps/core/container/Blob.h"
#include "mc/deps/core/file/PathView.h"
#include "mc/deps/core/image/Image.h"
#include "mc/deps/core/image/ImageFormat.h"
#include "mc/deps/core/image/ImageUsage.h"
#include "mc/deps/core/math/AlphaUsage.h"
#include "mc/deps/core/resource/ResourceLocation.h"
#include "mc/deps/core/sem_ver/SemVersionConstant.h"
#include "mc/deps/core_graphics/ImageBuffer.h"
#include "mc/deps/json/Reader.h"
#include "mc/deps/json/Value.h"
#include "mc/deps/minecraft_renderer/renderer/BedrockTexture.h"
#include "mc/deps/shared_types/v1_20_80/particle/ParticleEffectData.h"
#include "mc/util/ConstDeserializeDataParams.h"
#include "mc/util/MolangScriptArg.h"
#include "mc/util/MolangSerializer.h"
#include "mc/util/MolangVariableMap.h"
#include "mc/world/ParticleProvider.h"
#include "mc/world/ParticleSystemInterface.h"

#include "client/gameplay/ClientShooter.h"
#include "mod/TaczMod.h"
#include "pack/GunPackParser.h"

namespace tacz::client::render {
namespace {

struct RegisteredEffect {
    std::string definitionId;
    HashedString name;
    std::weak_ptr<ParticleEffectInfo> info;
};

struct Texture {
    std::unique_ptr<ResourceLocation> location;
    bool uploaded = false;
};

struct State {
    IClientInstance const* client = nullptr;
    uint64_t world = 0;
    uint64_t generation = 0;
    ParticleEffectGroup* group = nullptr;
    Bedrock::NonOwnerPointer<ParticleSystemEngine> engine;
    Bedrock::NonOwnerPointer<IMinecraftGame> game;
    std::weak_ptr<mce::TextureGroup> clientTextures;
    std::weak_ptr<mce::TextureGroup> levelTextures;
    std::map<std::string, Texture> textures;
    std::vector<RegisteredEffect> effects;
    bool emitted = false;
    bool emissionError = false;
};

std::mutex mutex;
State state;
uint64_t textureGeneration = 0;

auto& logger() { return TaczMod::getInstance().getSelf().getLogger(); }

void releaseLocked() {
    auto* engine = state.engine.get();
    auto* game = state.game.get();
    // The game can retain its group after the level renderer and engine are gone.
    if (state.group && ((engine && &engine->mParticleEffectGroup == state.group)
        || (game && &game->getParticleEffectGroup() == state.group))) {
        std::lock_guard groupLock(state.group->mParticleEffectInfoLock.get());
        auto& infos = state.group->mParticleEffectInfos.get();
        for (auto const& effect : state.effects) {
            auto it = infos.find(effect.name);
            if (it != infos.end() && it->second == effect.info.lock()) infos.erase(it);
        }
    }

    auto clientTextures = state.clientTextures.lock();
    auto levelTextures = state.levelTextures.lock();
    for (auto const& [path, texture] : state.textures) {
        if (clientTextures) clientTextures->unloadTexture(*texture.location, false);
        if (levelTextures && levelTextures != clientTextures) levelTextures->unloadTexture(*texture.location, false);
    }
    state = {};
}

void uploadParticleTexture(pack::GunPackRegistry const& packs, pack::TranslatedParticle const& particle,
    mce::TextureGroup& clientTextures, mce::TextureGroup& levelTextures) {
    if (!particle.textureId) return;
    auto const& path = particle.runtimeTexturePath;
    auto existing = state.textures.find(path);
    if (existing != state.textures.end()) {
        if (!existing->second.uploaded) throw std::runtime_error("previous texture upload failed");
        return;
    }

    auto const& id = *particle.textureId;
    auto png = packs.readFile(pack::assetPath(id, "textures", id.path.ends_with(".png") ? "" : ".png"),
        pack::ResourceLookup::Direct);
    if (!png || png->size() > std::numeric_limits<int>::max()) throw std::runtime_error("particle PNG missing or too large");
    int width = 0, height = 0;
    std::unique_ptr<stbi_uc, decltype(&stbi_image_free)> pixels(
        stbi_load_from_memory(reinterpret_cast<stbi_uc const*>(png->data()), static_cast<int>(png->size()),
            &width, &height, nullptr, 4), stbi_image_free);
    if (!pixels) throw std::runtime_error("invalid particle PNG");

    auto byteCount = size_t(width) * size_t(height) * 4;
    if (particle.bedrockMaterial == "particles_add"
        && particle.componentsJson.contains("minecraft:particle_appearance_lighting")) {
        constexpr int targetAlpha = 135;
        int maxAlpha = 0;
        for (size_t i = 3; i < byteCount; i += 4) maxAlpha = std::max(maxAlpha, int(pixels.get()[i]));
        if (maxAlpha > 0 && maxAlpha <= 96) {
            for (size_t i = 3; i < byteCount; i += 4) {
                auto& alpha = pixels.get()[i];
                alpha = static_cast<stbi_uc>((alpha * targetAlpha + maxAlpha / 2) / maxAlpha);
            }
        }
    }

    auto& texture = state.textures.emplace(path, Texture{
        std::make_unique<ResourceLocation>(Core::PathView(path), ResourceFileSystem::UserPackage)
    }).first->second;
    auto upload = [&](mce::TextureGroup& group) {
        mce::Image image(uint32_t(width), uint32_t(height), mce::ImageFormat::RGBA8Unorm, mce::ImageUsage::SRGB);
        image.mAlphaUsage = mce::AlphaUsage::Transparent;
        image.setRawImage(mce::Blob(pixels.get(), byteCount));
        auto& uploaded = group.uploadTexture(*texture.location, cg::ImageBuffer(std::move(image)));
        if (!uploaded.mBedrockTextureData.get()) throw std::runtime_error("particle texture upload failed");
    };
    upload(clientTextures);
    if (&levelTextures != &clientTextures) upload(levelTextures);
    texture.uploaded = true;
}

std::shared_ptr<ParticleEffectInfo> makeEffect(pack::TranslatedParticle const& particle,
    ParticleSystem::ParticleEffectComponentRegistry const& registry) {
    Json::Reader reader;
    Json::Value json;
    if (!reader.parse(particle.componentsJson.dump(), json, false)) throw std::runtime_error("native JSON parse failed");

    // The SDK exposes version conversion constructors. The default constructors are private.
    SemVersionConstant snowstormVersion;
    snowstormVersion.mMajor = 1;
    snowstormVersion.mMinor = 10;
    snowstormVersion.mPatch = 0;
    snowstormVersion.mValidVersion = true;
    SemVersion format(snowstormVersion);

    // The smoke direction expression needs a Molang engine version that supports math.acos.
    SemVersionConstant engineVersion;
    engineVersion.mMajor = 1;
    engineVersion.mMinor = 21;
    engineVersion.mPatch = 0;
    engineVersion.mValidVersion = true;
    MinEngineVersion minEngine{SemVersion(engineVersion)};
    ConstDeserializeDataParams params(json, format, minEngine);
    ParticleSystem::ParticleEffectData_Legacy legacy;
    legacy.mName = particle.identifier;
    legacy.mMaterialNameHash = HashedString(particle.bedrockMaterial);
    legacy.mTextureName = particle.runtimeTexturePath;
    legacy._extractComponents(params, registry);
    auto upgraded = ParticleSystem::ParticleEffectData_Legacy::upgrade(std::move(legacy));

    auto effect = std::make_shared<ParticleSystem::ParticleEffect>();
    effect->_generateEffectComponents(upgraded.mComponents.get(), &registry);
    if (effect->mEmitterRateComponents->empty()) throw std::runtime_error("particle has no native emitter rate component");
    effect->mName = particle.identifier;
    effect->mContainerName = particle.identifier;
    effect->mTextureName = particle.runtimeTexturePath;
    effect->mMaterialNameHash = HashedString(particle.bedrockMaterial);
    auto info = std::make_shared<ParticleEffectInfo>();
    info->mName = HashedString(particle.identifier);
    info->mContainerName = info->mName.get();
    info->mPtr = std::move(effect);
    return info;
}

bool syncLocked(IClientInstance& client, uint64_t worldToken) {
    if (!worldToken || worldToken != shooter::worldToken() || !shooter::ownsClient(&client)) return false;
    auto const& packs = TaczMod::getInstance().gunPacks();
    auto* lr = client.getLevelRenderer();
    auto* engine = lr ? lr->mParticleSystemEngine->get() : nullptr;
    auto clientTextures = client.getTextureGroup();
    if (!engine || !clientTextures || !lr->mTextureGroup) return false;
    auto levelTextures = lr->mTextureGroup;

    auto& group = engine->mParticleEffectGroup;
    if (state.client == &client && state.world == worldToken && state.generation == packs.generation()
        && state.group == &group && state.clientTextures.lock() == clientTextures && state.levelTextures.lock() == levelTextures) {
        state.engine = lr->mParticleSystemEngine.get();
        return true;
    }
    releaseLocked();
    state.client = &client;
    state.world = worldToken;
    state.generation = packs.generation();
    state.group = &group;
    state.engine = lr->mParticleSystemEngine.get();
    state.game = Bedrock::NonOwnerPointer<IMinecraftGame>(client.getMinecraftGame_DEPRECATED());
    state.clientTextures = clientTextures;
    state.levelTextures = levelTextures;

    ParticleSystem::ParticleEffectComponentRegistry registry;
    registerBedrockEffectComponents(registry);
    auto definitions = packs.particleDefinitions();
    definitions.insert({"tacz", "muzzle_flash_smoke"});
    definitions.insert({"tacz", "muzzle_flash"});
    state.effects.reserve(definitions.size());
    auto prefix = fmt::format("{}-{}-{}", worldToken, state.generation, ++textureGeneration);
    for (auto const& definition : definitions) {
        auto definitionId = definition.toString();
        std::optional<pack::TranslatedParticle> particle;
        auto registrationFailed = [&](char const* reason) {
            logger().warn("[runtime-particle] registered id={} mat={} tex={} ok=false error={}",
                particle ? particle->identifier : definitionId, particle ? particle->bedrockMaterial : "",
                particle ? particle->runtimeTexturePath : "", reason);
        };
        try {
            auto bytes = packs.readParticleDefinition(definition);
            if (!bytes) throw std::runtime_error("particle definition missing");
            particle = pack::translateGunPackParticle(pack::parseJsonText(*bytes), prefix);
            if (!particle) throw std::runtime_error("invalid particle definition");

            auto info = makeEffect(*particle, registry);
            uploadParticleTexture(packs, *particle, *clientTextures, *levelTextures);
            RegisteredEffect registered{definitionId, info->mName.get(), info};
            {
                std::lock_guard groupLock(group.mParticleEffectInfoLock.get());
                if (!group.mParticleEffectInfos->try_emplace(registered.name, info).second)
                    throw std::runtime_error("particle identifier already registered");
            }
            state.effects.push_back(std::move(registered));
            logger().info("[runtime-particle] registered id={} mat={} tex={} ok={}", particle->identifier,
                particle->bedrockMaterial, particle->runtimeTexturePath, true);
        } catch (std::exception const& e) { registrationFailed(e.what()); }
        catch (...) { registrationFailed("native exception"); }
    }
    return true;
}

void setVariable(MolangVariableMap& variables, char const* name, float value) {
    HashedString key(name);
    variables.setMolangVariable(key.getHash(), key.c_str(), MolangScriptArg(value));
}

void setSmokeDirections(MolangVariableMap& variables, std::optional<pack::WorldSmokeDirections> const& directions) {
    auto count = directions ? std::min(directions->count, directions->bases.size()) : 0;
    auto angleMode = count && directions->angleMode;
    auto spread = count ? directions->spread : 0.f;
    if (angleMode) spread = std::clamp(directions->spread, 0.f, 179.9f);
    setVariable(variables, "smoke_dir_n", static_cast<float>(count));
    setVariable(variables, "smoke_angle_mode", angleMode ? 1.f : 0.f);
    setVariable(variables, "smoke_spread", spread);
    auto setVector = [&](char const* prefix, std::size_t index, glm::vec3 value) {
        auto name = std::string(prefix) + char('0' + index) + "_x";
        setVariable(variables, name.c_str(), value.x);
        name.back() = 'y';
        setVariable(variables, name.c_str(), value.y);
        name.back() = 'z';
        setVariable(variables, name.c_str(), value.z);
    };
    // Initialize all slots so Molang always has finite inputs for its direction expressions.
    for (std::size_t index = 0; index < pack::MaxSmokeDirections; ++index) {
        auto const* basis = index < count ? &directions->bases[index] : nullptr;
        setVector("smoke_dir", index, basis ? basis->dir : glm::vec3(0.f));
        setVector("smoke_u", index, basis ? basis->u : glm::vec3(0.f));
        setVector("smoke_v", index, basis ? basis->v : glm::vec3(0.f));
    }
}

} // namespace

void syncRuntimeParticles(IClientInstance& client, uint64_t worldToken) {
    std::lock_guard lock(mutex);
    try { syncLocked(client, worldToken); }
    catch (std::exception const& e) { logger().warn("[runtime-particle] sync failed: {}", e.what()); }
    catch (...) { logger().warn("[runtime-particle] sync failed: native exception"); }
}

bool emitRuntimeParticle(IClientInstance& client, std::string_view id, Vec3 const& pos, float muzzleScale) {
    return emitRuntimeParticle(client, id, pos, muzzleScale, 0.f, 1.f, 0.f);
}

bool emitRuntimeParticle(IClientInstance& client, std::string_view id, Vec3 const& pos,
    float muzzleScale, float smokeScale, float initialSpeedScale, float smokeParticleCount,
    std::optional<pack::WorldSmokeDirections> const& smokeDirections) {
    auto world = shooter::worldToken();
    if (!world || !shooter::ownsClient(&client) || !std::isfinite(pos.x) || !std::isfinite(pos.y) || !std::isfinite(pos.z))
        return false;

    std::lock_guard lock(mutex);
    try {
        if (!syncLocked(client, world)) return false;

        auto effect = std::ranges::find_if(state.effects, [id](auto const& entry) {
            return entry.name.getString() == id || entry.definitionId == id;
        });
        if (effect == state.effects.end()) return false;
        auto info = effect->info.lock();
        if (!info || state.group->getParticleEffectInfo(effect->name) != info) return false;
        auto* level = client.getLevel();
        auto* system = level ? level->mParticleProvider.get()->mParticleSystemInterface.get() : nullptr;
        if (!system) return false;

        auto variables = MolangSerializer::deserializeVariableMap(Json::Value(Json::ValueType::ArrayValue));
        if (!variables) throw std::runtime_error("native empty Molang map creation failed");
        setVariable(*variables, "muzzle_scale", std::isfinite(muzzleScale) ? muzzleScale : 1.f);
        setVariable(*variables, "smoke_size", std::isfinite(smokeScale) && smokeScale > 0.f ? smokeScale : 0.f);
        setVariable(*variables, "smoke_vel", std::isfinite(initialSpeedScale) ? initialSpeedScale : 1.f);
        setVariable(*variables, "muzzle_speed", std::isfinite(initialSpeedScale) ? initialSpeedScale : 1.f);
        setVariable(*variables, "smoke_count", std::isfinite(smokeParticleCount) ? smokeParticleCount : 0.f);
        setSmokeDirections(*variables, smokeDirections);
        system->addParticleEffect(effect->name, pos, *variables);
        if (!state.emitted) {
            state.emitted = true;
            logger().info("[runtime-particle] emitted id={} pos=({:.2f},{:.2f},{:.2f})", effect->name.getString(), pos.x, pos.y, pos.z);
        }
        return true;
    } catch (std::exception const& e) {
        if (!state.emissionError) logger().warn("[runtime-particle] emit id={} failed: {}", id, e.what());
    } catch (...) {
        if (!state.emissionError) logger().warn("[runtime-particle] emit id={} failed: native exception", id);
    }
    state.emissionError = true;
    return false;
}

void releaseRuntimeParticles(IClientInstance const* client) {
    std::lock_guard lock(mutex);
    if (client && state.client != client) return;
    try { releaseLocked(); }
    catch (std::exception const& e) { logger().warn("[runtime-particle] release failed: {}", e.what()); }
    catch (...) { logger().warn("[runtime-particle] release failed: native exception"); }
}

} // namespace tacz::client::render
