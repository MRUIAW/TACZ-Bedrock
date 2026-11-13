#include "client/render/SkinTextureSource.h"

#include <chrono>
#include <algorithm>
#include <atomic>
#include <functional>
#include <mutex>
#include <thread>
#include <type_traits>
#include <unordered_set>
#include <utility>

#include "ll/api/io/Logger.h"
#include "ll/api/memory/Hook.h"
#include "ll/api/service/TargetedBedrock.h"
#include "mc/client/components/ClientSkin.h"
#include "mc/client/components/ClientSkinSystem.h"
#include "mc/client/game/IClientInstance.h"
#include "mc/client/game/ClientInstance.h"
#include "mc/client/multiplayer/ClientLevel.h"
#include "mc/client/player/LocalPlayer.h"
#include "mc/deps/ecs/gamerefs_entity/EntityRegistry.h"
#include "mc/deps/minecraft_renderer/renderer/BedrockTextureData.h"
#include "mc/world/Minecraft.h"
#include "mc/world/actor/player/AnimatedImageData.h"
#include "mc/world/actor/player/SerializedPersonaPieceHandle.h"
#include "mc/world/actor/player/SerializedSkinImpl.h"
#include "mc/world/actor/player/PlayerListEntry.h"
#include "mc/world/level/Level.h"
#include "client/gameplay/ClientShooter.h"
#include "model/SkinThreadReport.h"
#include "mod/TaczMod.h"

namespace tacz::client::render {
namespace {
using Clock = std::chrono::steady_clock;
using UpdateSkinSignature = void (ClientSkinInfoData::*)(SerializedSkinRef const&, mce::Image const*, mce::Image const*);
static_assert(std::is_same_v<decltype(&ClientSkinInfoData::updateSkin), UpdateSkinSignature>);
static_assert(std::is_same_v<decltype(&ClientSkinInfoData::$updateSkin), UpdateSkinSignature>);
static_assert(entt::type_hash<ClientSkin>::value() == 0x83B213AB);
static_assert(entt::component_traits<ClientSkin, EntityId>::page_size == 128);
// These complete declarations already existed in the 0.4.20 investigation.
// Keep the existing typed observer boundary; no additional native entry points.
using FrameUpdateSignature = void (*)(FrameUpdateContext&, IClientInstance&);
using CreateSkinSignature = void (*)(IClientInstance&, AnimationComponent&, SerializedSkinRef const&,
    mce::Image const*, mce::Image const*, bool, std::function<void()>);
static_assert(std::is_same_v<decltype(&ClientSkinSystem::frameUpdate), FrameUpdateSignature>);
static_assert(std::is_same_v<decltype(&ClientSkinSystem::createOrUpdate), CreateSkinSignature>);
static_assert(sizeof(ClientSkin) == 0x180); // 26.60.1 SDK: clang reports 384 bytes.
static_assert(sizeof(ClientSkinInfoData) == 328);
using Arm = SharedTypes::persona::ArmSizeType;
static_assert(static_cast<unsigned>(Arm::Slim) == static_cast<unsigned>(model::SkinArmSize::Slim));
static_assert(static_cast<unsigned>(Arm::Wide) == static_cast<unsigned>(model::SkinArmSize::Wide));

// Observer supplies invalidation and TACZ-owned thread diagnostics only.
// Never retain native info/texture pointers or read guarded metadata from a menu update.
std::mutex sourceMutex;
std::mutex observerDiagnosticMutex; // Never held during native calls or logging.
std::atomic<uint64_t> revision = 0;
std::atomic<unsigned> updatesInProgress = 0;
bool hooked = false;
std::thread::id renderThread;
std::thread::id lastUpdateThread;
uint64_t observedUpdates = 0;
int diagnosticRemaining = 0;
Clock::time_point diagnosticUntil;
std::string diagnosticKey;
std::weak_ptr<void> diagnosticOwner;
uint64_t boundWorld = 0;
std::unordered_set<std::string> boundFullIds; // strings only, never engine resources

LL_TYPE_INSTANCE_HOOK(ObserveClientSkinTexture, ll::memory::HookPriority::Normal, ClientSkinInfoData,
    &ClientSkinInfoData::$updateSkin, void, SerializedSkinRef const& skin,
    mce::Image const* image, mce::Image const* cape) {
    ++revision; // Invalidates even if the native update fails/throws.
    ++updatesInProgress;
    struct EndUpdate {
        ~EndUpdate() { ++revision; --updatesInProgress; }
    } endUpdate;
    {
        std::lock_guard lock(observerDiagnosticMutex);
        lastUpdateThread = std::this_thread::get_id();
        ++observedUpdates; // Global observer, not an association with the rendered player.
    }
    origin(skin, image, cape); // never hold a TACZ lock across native engine work
}

auto const* readable(SerializedSkinRef const& ref, RenderSkinTexture& out, char const* scope) {
    out.ownerScope = scope;
    out.ownerThreadHash = 0;
    auto const& owner = ref.mSkinImpl.get();
    // LL confirmed the game wrapper only contains mObject at offset zero.
    // SDK thread fields describe removed storage and must never be accessed.
    if (!owner) {
        out.ownerState = "missing";
        return static_cast<SerializedSkinImpl const*>(nullptr);
    }
    out.ownerState = "mobject-direct";
    return &owner->mObject;
}

bool unsupported(SerializedSkinImpl const& skin) {
    // Classic imports may carry geometry JSON. We use our own mesh and the engine's
    // published atlas; accepting JSON does not prove custom geometry uses classic UVs.
    return skin.mIsPersona || !skin.mPersonaPieces->empty() || !skin.mSkinAnimatedImages->empty()
        || !skin.mAnimationData->empty()
        || !model::classicArmWidth(static_cast<model::SkinArmSize>(skin.mArmSizeType), skin.mDefaultGeometryName.get());
}
} // namespace

void armSkinDiagnostics(int count) {
    std::lock_guard lock(sourceMutex);
    diagnosticRemaining = std::clamp(count, 0, 64);
    diagnosticUntil = Clock::now() + std::chrono::seconds(30);
    diagnosticKey.clear();
    diagnosticOwner.reset();
}

bool diagnoseSkinThreads() {
    auto const world = shooter::worldToken();
    if (!world) return false;
    auto client = ll::service::getClientInstance();
    if (!client || !shooter::ownsClient(&*client)) return false;
    auto* level = client->getLevel();
    auto* player = client->getLocalPlayer();
    if (!level || !player) return false;

    auto const commandThread = std::this_thread::get_id();
    std::thread::id recordedRender, recordedUpdate;
    {
        std::lock_guard lock(sourceMutex);
        recordedRender = renderThread; // existing render observation; no new per-frame work
    }
    {
        std::lock_guard lock(observerDiagnosticMutex);
        recordedUpdate = lastUpdateThread; // global observer, possibly another player's skin
    }
    auto const hash = [](std::thread::id id) -> uint64_t {
        return id == std::thread::id{} ? 0 : std::hash<std::thread::id>{}(id);
    };
    auto const markers = [&](SerializedSkinRef const* ref) {
        model::SkinThreadMarkers result;
        result.renderObserved = recordedRender != std::thread::id{};
        if (!ref) return result;
        auto const& owner = ref->mSkinImpl;
        result.present = bool(owner);
        result.useCount = owner.use_count(); // reference only: sampling does not increment it
        if (!owner) return result;
        // Game ThreadOwner now only contains mObject. SDK thread fields are stale.
        // This command samples shared ownership only; /taczskin probe reads mObject.
        return result;
    };

    auto const* localRef = player->mSkin.get();
    auto const path1 = markers(localRef);
    // Virtual const access to the player list; no MCNAPI manager helper or entry copy.
    auto const& list = std::as_const(*level).getPlayerList();
    auto const entry = list.find(player->getUuid());
    bool const found = entry != list.end();
    auto const* listRef = found ? &entry->second.mSkin.get() : nullptr;
    auto const path2 = markers(listRef);
    bool const bothPresent = path1.present && path2.present;
    bool sameControlBlock = false, samePointer = false;
    if (bothPresent) {
        auto const& first = localRef->mSkinImpl;
        auto const& second = listRef->mSkinImpl;
        sameControlBlock = !first.owner_before(second) && !second.owner_before(first);
        samePointer = first.get() == second.get();
    }
    if (shooter::worldToken() != world) return false;
    TaczMod::getInstance().getSelf().getLogger().info(
        "[skin-thread] world={} commandThreadHash={} renderThreadHash={} renderObserved={} commandSameRender={} lastGlobalUpdateThreadHash={} updateObserved={} commandSameGlobalUpdate={} path1=[skinRefPresent={} {}] path2=[tableSize={} found={} {} sameControlBlock={} samePointer={} relation={}] metadataRead=0",
        world, hash(commandThread), hash(recordedRender), recordedRender != std::thread::id{},
        recordedRender != std::thread::id{} && commandThread == recordedRender,
        hash(recordedUpdate), recordedUpdate != std::thread::id{},
        recordedUpdate != std::thread::id{} && commandThread == recordedUpdate,
        localRef != nullptr, model::formatSkinThreadMarkers(path1), list.size(), found,
        model::formatSkinThreadMarkers(path2), sameControlBlock, samePointer,
        model::skinThreadOwnerRelation(bothPresent, sameControlBlock, samePointer));
    return true;
}

void clearSkinTextureSource() {
    std::lock_guard lock(sourceMutex);
    ++revision;
    renderThread = {};
    {
        std::lock_guard observerLock(observerDiagnosticMutex);
        lastUpdateThread = {};
    }
    diagnosticKey.clear();
    diagnosticOwner.reset();
    diagnosticRemaining = 0;
}

void enableSkinTextureSource() {
    if (hooked) return;
    hooked = ObserveClientSkinTexture::hook() == 0;
    if (!hooked) TaczMod::getInstance().getSelf().getLogger().warn(
        "Skin update observer unavailable; native arms stay on default textures");
}

void disableSkinTextureSource() {
    if (hooked) ObserveClientSkinTexture::unhook();
    std::lock_guard lock(sourceMutex);
    hooked = false;
    ++revision;
    renderThread = {};
    {
        std::lock_guard observerLock(observerDiagnosticMutex);
        lastUpdateThread = {};
    }
    diagnosticRemaining = 0;
    diagnosticKey.clear();
    diagnosticOwner.reset();
}

RenderSkinTexture findRenderSkinTexture(IClientInstance& client, LocalPlayer& player) {
    RenderSkinTexture out;
    if (!shooter::worldToken() || !shooter::ownsClient(&client) || client.getLocalPlayer() != &player) {
        out.reason = "inactive-or-other-player"; return out;
    }
    std::lock_guard lock(sourceMutex);
    out.revision = revision;
    if (!hooked || updatesInProgress.load()) { out.reason = "skin-observer-unavailable-or-updating"; return out; }
    auto currentThread = std::this_thread::get_id();
    if (renderThread == std::thread::id{}) renderThread = currentThread;
    if (renderThread != currentThread) { out.reason = "render-thread-changed"; return out; }
    auto const& ref = player.mSkin.get();
    if (!ref) return out;
    out.skinOwner = ref->mSkinImpl;
    auto const* local = readable(*ref, out, "local");
    if (!local) { out.reason = "skin-owner-missing"; return out; }
    out.fullId = local->mFullId.get();
    out.geometry = local->mDefaultGeometryName.get();
    auto arm = out.arm = static_cast<model::SkinArmSize>(local->mArmSizeType);
    out.slim = model::classicArmWidth(arm, out.geometry).value_or(false);
    out.width = local->mSkinImage->mWidth;
    out.height = local->mSkinImage->mHeight;
    if (out.fullId.empty()) { out.reason = "skin-full-id-empty"; return out; }
    if (unsupported(*local)) { out.reason = "nonclassic-or-animated"; return out; }
    if ((out.width != 64 && out.width != 128) || out.height != out.width) {
        out.reason = "texture-layout-unsupported"; return out;
    }
    // Existing MCAPI empty() checks report membership only; JSON does not select our UVs.
    out.geometryJsonType = static_cast<int>(local->mGeometryData->type());
    out.mutableGeometryJsonType = static_cast<int>(local->mGeometryDataMutable->type());
    out.geometryJsonEmpty = local->mGeometryData->empty();
    out.mutableGeometryJsonEmpty = local->mGeometryDataMutable->empty();

    // Same typed registry route and full-ID key as native ClientSkinSystem::createOrUpdate.
    auto minecraft = std::as_const(client).getServerData();
    auto registryOwner = minecraft->getEntityRegistry();
    if (!registryOwner) { out.reason = "skin-registry-missing"; return out; }
    auto const& registry = std::as_const(registryOwner->mRegistry.get());
    auto const* storage = registry.storage<ClientSkin>(); // const lookup: cannot emplace storage
    if (!storage) { out.reason = "skin-storage-missing"; return out; }
    ClientSkin const* match = nullptr;
    // The const view also skips tombstones if the SDK component has in-place deletion.
    for (auto const [entity, entry] : registry.view<ClientSkin const>().each()) {
        (void)entity;
        auto const* stored = readable(entry.mSkinInfoData->mSkin.get(), out, "registry");
        if (!stored) { out.reason = "registry-skin-owner-missing"; return out; }
        auto const& storedOwner = entry.mSkinInfoData->mSkin->mSkinImpl;
        bool sameOwner = !ref->mSkinImpl.owner_before(storedOwner) && !storedOwner.owner_before(ref->mSkinImpl);
        bool sameId = stored->mFullId.get() == out.fullId;
        auto association = model::armSkinAssociation(sameOwner, sameId);
        if (association == model::SkinAssociation::Conflict) { out.reason = "skin-owner-id-mismatch"; return out; }
        if (association == model::SkinAssociation::Unrelated) continue;
        if (match) { out.reason = "skin-association-ambiguous"; return out; }
        if (unsupported(*stored) || stored->mArmSizeType != local->mArmSizeType
            || stored->mDefaultGeometryName.get() != out.geometry) {
            out.reason = "skin-metadata-mismatch"; return out;
        }
        match = &entry;
    }
    if (!match) { out.reason = "skin-resource-not-found"; return out; }
    if (match->mReferenceCount <= 0) { out.reason = "skin-resource-unreferenced"; return out; }
    auto const& info = match->mSkinInfoData.get();
    if (info.mSubClientId != client.getClientSubId()) {
        out.reason = "skin-subclient-mismatch"; return out;
    }
    auto data = info.mSkinTexture->mBedrockTextureData;
    model::ArmSkinEvidence evidence;
    evidence.associated = true;
    evidence.initialized = match->mInitialized;
    evidence.loadingGeometry = match->mIsLoadingGeometry;
    evidence.geometryPresent = bool(match->mClientSkinGeometryGroup.get());
    evidence.valid = info.mValid;
    evidence.dirty = info.mIsDirty;
    evidence.unsupported = !info.mSkinAnimatedTextures->empty();
    evidence.arm = arm;
    evidence.geometry = out.geometry;
    if (data) {
        out.width = evidence.width = data->mTextureDescription->mWidth;
        out.height = evidence.height = data->mTextureDescription->mHeight;
        evidence.loaded = (static_cast<unsigned>(data->mTextureLoadState)
            & static_cast<unsigned>(TextureLoadState::LoadedBit)) != 0;
        evidence.missing = data->mIsMissingTexture == IsMissingTexture::Yes;
        auto const& block = data->mClientTexture->mResourcePointerBlock;
        // ResourceBlockTemplate::get() is declared without a linkable definition in this SDK.
        // Use its complete typed resource member; never add an ABI shim or inspect raw storage.
        auto const* handle = block ? block->mResource.get() : nullptr;
        evidence.handle = block && block->mTrackingBlock.mIsValid.load()
            && handle && !std::holds_alternative<std::monostate>(*handle);
        if (evidence.handle) {
            if (auto const* resolved = std::get_if<mce::ClientResourcePointer<dragon::ResolvedTextureResource>>(handle)) {
                auto const& resolvedBlock = resolved->mResourcePointerBlock;
                evidence.handle = resolvedBlock && resolvedBlock->mTrackingBlock.mIsValid.load()
                    && bool(resolvedBlock->mResource);
            }
        }
    }
    auto selection = model::selectArmSkin(evidence);
    out.slim = selection.slim;
    out.reason = selection.reason;
    if (updatesInProgress.load() || revision.load() != out.revision) {
        out.reason = "skin-update-during-selection";
        return out;
    }
    if (selection.native) {
        out.handle.emplace(data->mClientTexture.get());
        out.texture = std::move(data);
    }
    return out;
}

void diagnoseArmSkin(RenderSkinTexture const& skin, uint64_t world) {
    std::lock_guard lock(sourceMutex);
    if (world != boundWorld) {
        boundWorld = world;
        boundFullIds.clear();
    }
    if (world && skin.texture && boundFullIds.insert(skin.fullId).second) {
        TaczMod::getInstance().getSelf().getLogger().info(
            "[arm-skin] bound native skin full-id={} geometry={} slim={} size={}x{}",
            skin.fullId, skin.geometry, skin.slim, skin.width, skin.height);
    }
    if (!diagnosticRemaining || Clock::now() > diagnosticUntil) return;
    std::thread::id updateThread;
    uint64_t updateCount;
    {
        std::lock_guard observerLock(observerDiagnosticMutex);
        updateThread = lastUpdateThread;
        updateCount = observedUpdates;
    }
    auto const renderHash = std::hash<std::thread::id>{}(std::this_thread::get_id());
    bool const updateObserved = updateThread != std::thread::id{};
    auto const updateHash = updateObserved ? std::hash<std::thread::id>{}(updateThread) : 0;
    std::string key = std::to_string(world) + ':' + skin.fullId + ':' + skin.geometry
        + ':' + std::to_string(static_cast<unsigned>(skin.arm))
        + ':' + std::to_string(skin.geometryJsonType) + ':' + std::to_string(skin.geometryJsonEmpty)
        + ':' + std::to_string(skin.mutableGeometryJsonType) + ':' + std::to_string(skin.mutableGeometryJsonEmpty)
        + ':' + skin.reason + ':' + (skin.slim ? "slim:" : "wide:")
        + std::to_string(skin.width) + 'x' + std::to_string(skin.height)
        + ':' + skin.ownerScope + ':' + skin.ownerState + ':' + std::to_string(skin.ownerThreadHash)
        + ':' + std::to_string(renderHash) + ':' + std::to_string(updateObserved)
        + ':' + std::to_string(updateHash);
    bool sameOwner = !diagnosticOwner.owner_before(skin.skinOwner) && !skin.skinOwner.owner_before(diagnosticOwner);
    if (key == diagnosticKey && sameOwner) return;
    diagnosticKey = std::move(key);
    diagnosticOwner = skin.skinOwner;
    --diagnosticRemaining;
    TaczMod::getInstance().getSelf().getLogger().info(
        "[arm-skin] world={} source={} layout={} size={}x{} reason={} fullId={} geometry={} slim={} armRaw={} armCheck={} geometryJsonType={} geometryJsonEmpty={} mutableGeometryJsonType={} mutableGeometryJsonEmpty={} revision={} ownerScope={} ownerState={} ownerThreadHash={} renderThreadHash={} updateObserved={} lastGlobalUpdateThreadHash={} lastGlobalUpdateSameRender={} observedUpdates={} (global update may belong to another skin; hashes are correlation only)",
        world, skin.texture ? "native" : "default", skin.slim ? "slim" : "wide",
        skin.width, skin.height, skin.reason, skin.fullId, skin.geometry, skin.slim,
        static_cast<unsigned>(skin.arm), model::armEnumMismatch(skin.arm, skin.geometry) ? "arm-enum-mismatch" : "none",
        skin.geometryJsonType, skin.geometryJsonEmpty, skin.mutableGeometryJsonType, skin.mutableGeometryJsonEmpty,
        skin.revision, skin.ownerScope, skin.ownerState,
        skin.ownerThreadHash, renderHash, updateObserved, updateHash,
        updateObserved && updateThread == std::this_thread::get_id(), updateCount);
}

} // namespace tacz::client::render
