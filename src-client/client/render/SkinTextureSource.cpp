#include "client/render/SkinTextureSource.h"
#include "client/render/SkinBindingSnapshot.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <mutex>
#include <thread>
#include <type_traits>
#include <utility>
#include <vector>
#include <fmt/format.h>
#include "ll/api/io/Logger.h"
#include "ll/api/memory/Hook.h"
#include "ll/api/service/TargetedBedrock.h"
#include "mc/client/components/ClientSkin.h"
#include "mc/client/game/IClientInstance.h"
#include "mc/client/game/ClientInstance.h"
#include "mc/client/multiplayer/ClientLevel.h"
#include "mc/client/player/LocalPlayer.h"
#include "mc/deps/minecraft_renderer/renderer/BedrockTextureData.h"
#include "mc/world/actor/player/PlayerListEntry.h"
#include "mc/world/level/Level.h"
#include "client/gameplay/ClientShooter.h"
#include "model/SkinThreadReport.h"
#include "mod/TaczMod.h"

namespace tacz::client::render {
namespace {
using Clock = std::chrono::steady_clock;
using namespace skinsnapshot;
using UpdateSkinSignature = void (ClientSkinInfoData::*)(SerializedSkinRef const&, mce::Image const*, mce::Image const*);
static_assert(std::is_same_v<decltype(&ClientSkinInfoData::$updateSkin), UpdateSkinSignature>);
static_assert(std::is_same_v<decltype(&ClientSkinInfoData::$dtor), void (ClientSkinInfoData::*)()>);
static_assert(sizeof(ClientSkin) == 384 && sizeof(ClientSkinInfoData) == 328);
static_assert(sizeof(mce::ClientTexture) == 16);
static_assert(static_cast<unsigned>(SharedTypes::persona::ArmSizeType::Slim)
    == static_cast<unsigned>(model::SkinArmSize::Slim));
static_assert(static_cast<unsigned>(SharedTypes::persona::ArmSizeType::Wide)
    == static_cast<unsigned>(model::SkinArmSize::Wide));

std::mutex sourceMutex, observerDiagnosticMutex;
std::atomic<uint64_t> revision = 0;
std::atomic<unsigned> updatesInProgress = 0;
std::atomic<bool> observersReady = false;
bool hooked = false, lifetimeHooked = false, layoutHealthy = true;
bool metadataStrict = false;
std::string lastMetadataDiagnostic;
uint64_t lifetimeGeneration = 0, destructorCalls = 0, candidateRevocations = 0, clearGeneration = 0;
std::thread::id renderThread, lastUpdateThread;
uint64_t observedUpdates = 0;
int diagnosticRemaining = 0;
Clock::time_point diagnosticUntil, nextAutomaticLog;
std::string diagnosticKey, automaticKey;
std::weak_ptr<void> diagnosticOwner;
ClientSkinInfoData const* candidateInfo = nullptr;
uintptr_t candidatePlayer = 0;
uint64_t candidateWorld = 0;
uint64_t candidateGeneration = 0;

// A bounded callback catalog, not an ECS search. No native info is dereferenced
// until its retained serialized owner matches the current local player exactly.
// Entries are removed by update/dtor and mod disable. Resource clears revoke the
// selected candidate but retain observed live addresses so re-entry/reload does
// not depend on a redundant native updateSkin callback.
struct Observation {
    ClientSkinInfoData const* info;
    Owner owner;
    std::thread::id thread;
    uint64_t generation;
    std::string fullId;
};
std::vector<Observation> observations;

auto& logger() { return TaczMod::getInstance().getSelf().getLogger(); }
std::string metadataDiagnostic(model::SkinMetadataFields const& fields, bool read,
    model::SkinMetadataDecision decision) {
    return fmt::format("read={} persona={} imagesEmpty={} piecesEmpty={} animationEmpty={} geometryEmpty={} mutableEmpty={} geometryType={} geometrySize={} mutableType={} mutableSize={} allowed={} relaxed={}",
        read, fields.persona, fields.imagesEmpty, fields.piecesEmpty, fields.animationEmpty,
        fields.geometryEmpty, fields.mutableEmpty, fields.geometryType, fields.geometrySize,
        fields.mutableType, fields.mutableSize, decision.allowed, model::skinMetadataRelaxation(decision));
}
void revokeCandidate() {
    if (!candidateInfo) return;
    ++candidateRevocations;
    candidateInfo = nullptr;
    candidatePlayer = 0; candidateWorld = 0;
    candidateGeneration = 0;
    ++lifetimeGeneration;
}
void forget(ClientSkinInfoData const* info) {
    if (candidateInfo == info) revokeCandidate();
    std::erase_if(observations, [info](auto const& item) { return item.info == info; });
}
void failLayout() {
    layoutHealthy = false;
    revokeCandidate();
    observations.clear();
}

LL_TYPE_INSTANCE_HOOK(ObserveClientSkinTexture, ll::memory::HookPriority::Normal, ClientSkinInfoData,
    &ClientSkinInfoData::$updateSkin, void, SerializedSkinRef const& skin,
    mce::Image const* image, mce::Image const* cape) {
    ++updatesInProgress; ++revision;
    uint64_t began = 0, generation = 0;
    {
        std::lock_guard lock(sourceMutex);
        forget(this); began = clearGeneration; generation = ++lifetimeGeneration;
        if (observersReady.load() && layoutHealthy) {
            if (observations.size() >= 128) failLayout();
            else observations.push_back({this, {}, std::this_thread::get_id(), generation});
        }
    }
    struct EndUpdate { ~EndUpdate() { ++revision; --updatesInProgress; } } endUpdate;
    {
        std::lock_guard lock(observerDiagnosticMutex);
        lastUpdateThread = std::this_thread::get_id(); ++observedUpdates;
    }
    origin(skin, image, cape);
    std::lock_guard lock(sourceMutex);
    if (!observersReady.load() || !layoutHealthy
        || !model::canPublishSkinObservation(hooked, lifetimeHooked, began, clearGeneration, false)) return;
    auto pending = std::find_if(observations.begin(), observations.end(), [&](auto const& item) {
        return item.info == this && item.generation == generation;
    });
    // An intervening dtor or recursive/newer update removes this exact ticket.
    if (pending == observations.end()) return;
    Owner retained;
    // The callback supplies a live ref; retain only after the bounded ABI probe.
    SharedHeader incoming{};
    if (!copy(&incoming, &skin.mSkinImpl, sizeof(incoming))) { failLayout(); return; }
    if (!incoming.object && !incoming.control) {
        // A native empty/clearing update is a normal withdrawal, not ABI failure.
        forget(this);
        return;
    }
    if (!owner(&skin, retained)) { failLayout(); return; }
    std::string updateId;
    if (!string(retained.get(), offsetof(SerializedSkinImpl, mFullId), updateId)) { failLayout(); return; }
    pending->owner = std::move(retained);
    pending->fullId = std::move(updateId);
}

LL_TYPE_INSTANCE_HOOK(ObserveClientSkinDestruction, ll::memory::HookPriority::Normal,
    ClientSkinInfoData, &ClientSkinInfoData::$dtor, void) {
    {
        std::lock_guard lock(sourceMutex);
        ++destructorCalls; ++lifetimeGeneration; ++revision;
        forget(this);
    }
    origin();
}

// Variant access is confined to a POD leaf after the block/resource page probes.
using TextureResource = std::variant<std::monostate, mce::Texture,
    mce::ClientResourcePointer<dragon::ResolvedTextureResource>>;
__declspec(noinline) bool resourceLeaf(TextureResource const* resource,
    mce::ClientResourcePointer<dragon::ResolvedTextureResource> const** resolved) noexcept {
    __try {
        if (resource->valueless_by_exception() || std::holds_alternative<std::monostate>(*resource)) return false;
        *resolved = std::get_if<mce::ClientResourcePointer<dragon::ResolvedTextureResource>>(resource);
        return true;
    } __except (GetExceptionCode() == EXCEPTION_ACCESS_VIOLATION
        || GetExceptionCode() == EXCEPTION_IN_PAGE_ERROR ? EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_SEARCH) {
        ++sehIntercepts; return false;
    }
}

bool textureHandle(BedrockTextureData const& data, RenderSkinTexture& out) {
    using Block = mce::ResourceBlockTemplate<TextureResource>;
    std::shared_ptr<Block> block;
    if (!retainChecked(block, &data.mClientTexture->mResourcePointerBlock)) return false;
    uint8_t valid = 0;
    uintptr_t resource = 0;
    if (!field(block.get(), offsetof(Block, mTrackingBlock) + offsetof(mce::PerFrameHandleTracker, mIsValid), valid)
        || valid != 1 || !field(block.get(), offsetof(Block, mResource), resource)
        || !readable(reinterpret_cast<void const*>(resource), sizeof(TextureResource))) return false;
    mce::ClientResourcePointer<dragon::ResolvedTextureResource> const* resolved = nullptr;
    if (!resourceLeaf(reinterpret_cast<TextureResource const*>(resource), &resolved)) return false;
    if (resolved) {
        using ResolvedBlock = mce::ResourceBlockTemplate<dragon::ResolvedTextureResource>;
        std::shared_ptr<ResolvedBlock> resolvedBlock;
        if (!retainChecked(resolvedBlock, &resolved->mResourcePointerBlock)
            || !field(resolvedBlock.get(), offsetof(ResolvedBlock, mTrackingBlock)
                + offsetof(mce::PerFrameHandleTracker, mIsValid), valid) || valid != 1
            || !field(resolvedBlock.get(), offsetof(ResolvedBlock, mResource), resource) || !resource) return false;
    }
    // Guard the typed native copy, then replace its block with the validated
    // retained block. No byte-cast object is allowed to reach renderMesh.
    alignas(mce::ClientTexture) unsigned char storage[sizeof(mce::ClientTexture)]{};
    auto held = reinterpret_cast<mce::ClientTexture*>(storage);
    if (!retainTexture(storage, &data.mClientTexture.get())) return false;
    SharedHeader copied{}, expected{};
    std::memcpy(&copied, &held->mResourcePointerBlock, sizeof(copied));
    std::memcpy(&expected, &block, sizeof(expected));
    if (copied != expected) {
        // Native publication raced the copy. Do not destroy an unverified block;
        // quarantine this partial reference and disable binding via the fault gate.
        ++snapshotRejects;
        return false;
    }
    held->mResourcePointerBlock = std::move(block);
    out.handle.emplace(std::move(*held));
    held->~ClientTexture();
    return true;
}
} // namespace

void armSkinDiagnostics(int count) {
    std::lock_guard lock(sourceMutex);
    diagnosticRemaining = std::clamp(count, 0, 64);
    diagnosticUntil = Clock::now() + std::chrono::seconds(30);
    diagnosticKey.clear(); diagnosticOwner.reset();
    logger().info("[arm-skin] diag hooks update={} dtor={} ready={} selfcheck={} lifecycle={} candidateGeneration={} dtorCalls={} revocations={} observations={} vqIntercepts={} sehIntercepts={} snapshotRejects={} selected={}",
        hooked, lifetimeHooked, observersReady.load(), layoutHealthy, lifetimeGeneration,
        candidateGeneration, destructorCalls, candidateRevocations, observations.size(), queryIntercepts.load(), sehIntercepts.load(), snapshotRejects.load(), candidateInfo != nullptr);
    logger().info("[arm-skin] diag strict={} metadataSnapshot=last-render {}", metadataStrict,
        lastMetadataDiagnostic.empty() ? "unavailable (await owning render draw)" : lastMetadataDiagnostic);
}

void setSkinMetadataStrict(bool strict) {
    std::lock_guard lock(sourceMutex);
    metadataStrict = strict;
    ++revision;
    revokeCandidate();
    diagnosticKey.clear(); automaticKey.clear(); lastMetadataDiagnostic.clear();
    nextAutomaticLog = {};
    logger().info("[arm-skin] strict={} policy={}", strict, strict ? "json-empty-required" : "classic-json-relaxed");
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
    ++revision; ++clearGeneration; ++lifetimeGeneration; revokeCandidate(); renderThread = {};
    lastMetadataDiagnostic.clear();
    std::erase_if(observations, [](auto const& observed) { return !observed.owner; });
    // Keep the explicit diagnostic window alive across a resource/dimension clear.
    diagnosticKey.clear(); automaticKey.clear();
}

void enableSkinTextureSource() {
    if (hooked || lifetimeHooked) return;
    lifetimeHooked = ObserveClientSkinDestruction::hook() == 0;
    hooked = ObserveClientSkinTexture::hook() == 0;
    observersReady.store(hooked && lifetimeHooked);
    logger().info("[arm-skin] hooks update={} dtor={} ready={} sizeofClientSkin={} sizeofInfo={} reason={}",
        hooked, lifetimeHooked, observersReady.load(), sizeof(ClientSkin), sizeof(ClientSkinInfoData),
        observersReady.load() ? "layout-probe-pending" : "skin-lifetime-observer-unavailable");
    logger().info("[arm-skin] layout offsets infoSkin={} subclient={} texture={} dirty={} valid={} fullId={} geometry={} arm={} persona={} sharedPtrBytes={} threadFieldsRead=0",
        offsetof(ClientSkinInfoData, mSkin), offsetof(ClientSkinInfoData, mSubClientId),
        offsetof(ClientSkinInfoData, mSkinTexture), offsetof(ClientSkinInfoData, mIsDirty),
        offsetof(ClientSkinInfoData, mValid), offsetof(SerializedSkinImpl, mFullId),
        offsetof(SerializedSkinImpl, mDefaultGeometryName), offsetof(SerializedSkinImpl, mArmSizeType),
        offsetof(SerializedSkinImpl, mIsPersona), sizeof(SharedHeader));
}

void disableSkinTextureSource() {
    observersReady.store(false);
    if (hooked) ObserveClientSkinTexture::unhook();
    if (lifetimeHooked) ObserveClientSkinDestruction::unhook();
    std::lock_guard lock(sourceMutex);
    hooked = lifetimeHooked = false;
    ++revision; ++clearGeneration; revokeCandidate(); observations.clear(); renderThread = {};
    diagnosticRemaining = 0; diagnosticKey.clear(); automaticKey.clear();
    lastMetadataDiagnostic.clear();
}

RenderSkinTexture findRenderSkinTexture(IClientInstance& client, LocalPlayer& player) {
    RenderSkinTexture out;
    auto world = shooter::worldToken();
    if (!world || !shooter::ownsClient(&client) || client.getLocalPlayer() != &player) {
        out.reason = "inactive-or-other-player"; return out;
    }
    std::lock_guard lock(sourceMutex);
    out.revision = revision.load();
    out.strict = metadataStrict;
    auto thread = std::this_thread::get_id();
    if (renderThread == std::thread::id{}) renderThread = thread;
    if (auto reason = model::skinBindingGate(observersReady.load(), layoutHealthy,
        updatesInProgress.load() != 0, renderThread == thread)) { out.reason = reason; return out; }
    out.ownerScope = "local"; out.ownerState = "protected-mobject";
    uintptr_t refAddress = 0;
    Owner localOwner;
    if (!field(&player, offsetof(Player, mSkin), refAddress)
        || !owner(reinterpret_cast<SerializedSkinRef const*>(refAddress), localOwner)) {
        out.reason = "local-owner-unreadable"; revokeCandidate(); return out;
    }
    out.skinOwner = localOwner;
    Metadata local;
    if (!metadata(localOwner, local)) { out.reason = "local-layout-selfcheck-failed"; failLayout(); return out; }
    out.fullId = local.id; out.geometry = local.geometry;
    out.armRaw = local.arm;
    out.width = local.width; out.height = local.height;
    out.metadata = local; out.metadataRead = true;
    out.metadataDecision = model::classicSkinMetadata(local, local.geometry, local.width, local.height, out.strict);
    out.widthSource = model::classicSkinWidthSource(local.geometry);
    out.slim = model::classicArmWidth(static_cast<model::SkinArmSize>(local.arm), local.geometry).value_or(false);
    if (!model::classicSkinTextureSize(local.width, local.height)) {
        out.width = local.width; out.height = local.height;
        out.reason = local.width == 64 && local.height == 32 ? "legacy-skin-default-arms" : "texture-layout-unsupported";
        revokeCandidate(); return out;
    }
    if (!out.metadataDecision.allowed) { out.reason = "nonclassic-or-animated-or-custom-geometry"; revokeCandidate(); return out; }
    Observation const* match = nullptr;
    auto localIdentity = identity(localOwner);
    for (auto const& observed : observations) {
        if (!model::skinBindingMatches(localIdentity, identity(observed.owner), local.id, observed.fullId)) continue;
        if (match) { out.reason = "skin-association-ambiguous"; revokeCandidate(); return out; }
        match = &observed;
    }
    if (!match) { out.reason = "skin-update-not-observed"; revokeCandidate(); return out; }
    if (match->thread != thread) { out.reason = "skin-update-thread-unverified"; revokeCandidate(); return out; }
    auto info = match->info;
    Owner storedOwner;
    Metadata stored;
    uint8_t valid = 0, dirty = 0, subclient = 0;
    bool animatedEmpty = false;
    if (!readable(info, sizeof(ClientSkinInfoData))
        || !owner(&info->mSkin.get(), storedOwner) || !metadata(storedOwner, stored)
        || !field(info, offsetof(ClientSkinInfoData, mValid), valid) || !model::boolLooksValid(valid)
        || !field(info, offsetof(ClientSkinInfoData, mIsDirty), dirty) || !model::boolLooksValid(dirty)
        || !field(info, offsetof(ClientSkinInfoData, mSubClientId), subclient)
        || !emptyVector(info, offsetof(ClientSkinInfoData, mSkinAnimatedTextures), sizeof(BedrockTexture), animatedEmpty)) {
        out.reason = "info-layout-selfcheck-failed"; failLayout(); return out;
    }
    out.storedMetadata = stored; out.storedMetadataRead = true;
    out.storedMetadataDecision = model::classicSkinMetadata(stored, stored.geometry, stored.width, stored.height, out.strict);
    if (!model::skinBindingMatches(localIdentity, identity(storedOwner), local.id, stored.id)
        || stored.geometry != local.geometry || !out.storedMetadataDecision.allowed || stored.width != local.width || stored.height != local.height) {
        out.reason = "skin-owner-id-metadata-mismatch"; revokeCandidate(); return out;
    }
    if (subclient != static_cast<uint8_t>(client.getClientSubId())) {
        out.reason = "skin-subclient-mismatch"; revokeCandidate(); return out;
    }
    if (candidateInfo != info || candidatePlayer != reinterpret_cast<uintptr_t>(&player) || candidateWorld != world) {
        revokeCandidate(); candidateInfo = info; candidatePlayer = reinterpret_cast<uintptr_t>(&player); candidateWorld = world;
        candidateGeneration = match->generation;
    }
    model::ArmSkinEvidence evidence;
    evidence.associated = true;
    // Our classic mesh needs no native geometry resource; publication is gated by
    // the info's valid/dirty flags and the actual color texture below.
    evidence.initialized = evidence.geometryPresent = true; evidence.loadingGeometry = false;
    evidence.valid = valid != 0; evidence.dirty = dirty != 0;
    evidence.unsupported = !animatedEmpty; evidence.arm = static_cast<model::SkinArmSize>(local.arm);
    evidence.geometry = out.geometry;
    std::shared_ptr<BedrockTextureData> data;
    if (!evidence.valid || evidence.dirty || evidence.unsupported) {
        out.reason = model::selectArmSkin(evidence).reason; return out;
    }
    SharedHeader textureHeader{};
    auto textureSource = &info->mSkinTexture->mBedrockTextureData;
    if (!copy(&textureHeader, textureSource, sizeof(textureHeader))) {
        out.reason = "texture-owner-unreadable"; failLayout(); return out;
    }
    if (!textureHeader.object) { out.reason = "texture-pending"; return out; }
    if (!retainChecked(data, textureSource)) { out.reason = "texture-owner-unreadable"; failLayout(); return out; }
    uint8_t missing = 0, load = 0;
    if (!field(data.get(), offsetof(BedrockTextureData, mTextureDescription) + offsetof(mce::TextureDescription, mWidth), out.width)
        || !field(data.get(), offsetof(BedrockTextureData, mTextureDescription) + offsetof(mce::TextureDescription, mHeight), out.height)
        || !field(data.get(), offsetof(BedrockTextureData, mIsMissingTexture), missing)
        || !field(data.get(), offsetof(BedrockTextureData, mTextureLoadState), load) || missing > 1) {
        out.reason = "texture-layout-selfcheck-failed"; failLayout(); return out;
    }
    evidence.width = out.width; evidence.height = out.height;
    evidence.loaded = (load & static_cast<uint8_t>(TextureLoadState::LoadedBit)) != 0;
    evidence.missing = missing == static_cast<uint8_t>(IsMissingTexture::Yes);
    if (out.width != local.width || out.height != local.height) { out.reason = "texture-size-mismatch"; return out; }
    auto queryBefore = queryIntercepts.load(), sehBefore = sehIntercepts.load(), snapshotBefore = snapshotRejects.load();
    if (evidence.loaded && !evidence.missing) evidence.handle = textureHandle(*data, out);
    if (queryIntercepts.load() != queryBefore || sehIntercepts.load() != sehBefore || snapshotRejects.load() != snapshotBefore) {
        out.reason = "texture-handle-unreadable"; out.handle.reset(); failLayout(); return out;
    }
    auto selection = model::selectArmSkin(evidence);
    out.reason = selection.reason;
    if (updatesInProgress.load() || revision.load() != out.revision || shooter::worldToken() != world) {
        out.reason = "skin-update-during-selection"; out.handle.reset(); return out;
    }
    if (selection.native) out.texture = std::move(data);
    else out.handle.reset();
    return out;
}

void diagnoseArmSkin(RenderSkinTexture const& skin, uint64_t world) {
    std::lock_guard lock(sourceMutex);
    auto now = Clock::now();
    auto metadataText = fmt::format("world={} reason={} size={}x{} strict={} widthSource={} armRaw={} slim={} geometry={} local=[{}] stored=[{}]",
        world, skin.reason, skin.width, skin.height, skin.strict, skin.widthSource, skin.armRaw, skin.slim, skin.geometry,
        metadataDiagnostic(skin.metadata, skin.metadataRead, skin.metadataDecision),
        metadataDiagnostic(skin.storedMetadata, skin.storedMetadataRead, skin.storedMetadataDecision));
    lastMetadataDiagnostic = metadataText;
    std::string key = std::to_string(world) + ':' + skin.fullId + ':' + skin.reason
        + ':' + std::to_string(skin.width) + 'x' + std::to_string(skin.height) + ':' + metadataText;
    bool explicitLog = diagnosticRemaining && now <= diagnosticUntil && key != diagnosticKey;
    bool automaticLog = key != automaticKey && now >= nextAutomaticLog;
    if (!explicitLog && !automaticLog) return;
    if (explicitLog) { --diagnosticRemaining; diagnosticKey = key; }
    automaticKey = key; nextAutomaticLog = now + std::chrono::seconds(2);
    logger().info("[arm-skin] path=update-observer-single-info world={} source={} reason={} class={} size={}x{} slim={} armRaw={} ready={} hooksUpdate={} hooksDtor={} selfcheck={} lifecycle={} candidateGeneration={} candidate={} revocations={} observations={} dtorCalls={} revision={} vqIntercepts={} sehIntercepts={} snapshotRejects={} geometry={} {}",
        world, skin.texture ? "native" : "default", skin.reason, model::skinFallbackClass(skin.reason),
        skin.width, skin.height, skin.slim, skin.armRaw, skin.handle.has_value(), hooked, lifetimeHooked, layoutHealthy,
        lifetimeGeneration, candidateGeneration, candidateInfo != nullptr, candidateRevocations, observations.size(), destructorCalls,
        skin.revision, queryIntercepts.load(), sehIntercepts.load(), snapshotRejects.load(), skin.geometry, metadataText);
}
} // namespace tacz::client::render
