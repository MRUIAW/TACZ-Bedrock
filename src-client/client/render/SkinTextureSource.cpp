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
std::atomic<uint64_t> diagnosticRequest = 0;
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

struct RenderEvaluationCache {
    model::SkinEvaluationCache policy;
    RenderSkinTexture result, unavailable;
    ClientSkinInfoData const* info = nullptr; // compare/read only under sourceMutex and matching revision
    SkinEvaluationMetrics metrics;
    uint64_t state = 1, snapshotState = 0, loggedState = 0, handledRequest = 0;
    RenderSkinTexture const* diagnosticSource = nullptr;
    char const* diagnosticReason = nullptr;
    uint64_t diagnosticWorld = 0, diagnosticRevision = 0;
    Clock::time_point nextDiagnosticCheck;
    std::string diagnosticText;
};
thread_local RenderEvaluationCache renderEvaluation;
double milliseconds(Clock::time_point start) {
    return std::chrono::duration<double, std::milli>(Clock::now() - start).count();
}
bool sameDecision(RenderSkinTexture const& a, RenderSkinTexture const& b) {
    return a.fullId == b.fullId && a.geometry == b.geometry && a.reason == b.reason
        && a.width == b.width && a.height == b.height && a.slim == b.slim && a.armRaw == b.armRaw
        && a.strict == b.strict && a.metadataRead == b.metadataRead && a.storedMetadataRead == b.storedMetadataRead
        && a.metadata == b.metadata && a.storedMetadata == b.storedMetadata
        && a.metadataDecision == b.metadataDecision && a.storedMetadataDecision == b.storedMetadataDecision
        && a.handleEvidence == b.handleEvidence;
}

// Identity only: preserve page/SEH checks, but never retain or dereference the
// owner on a fallback hit. These two bounded reads are measured separately.
bool localIdentity(LocalPlayer const* player, model::SkinEvaluationKey& key) noexcept {
    if (!field(player, offsetof(Player, mSkin), key.skinRef)) return false;
    SharedHeader header{};
    if (key.skinRef && !field(reinterpret_cast<void const*>(key.skinRef),
        offsetof(SerializedSkinRef, mSkinImpl), header)) return false;
    key.owner = header.object; key.control = header.control;
    return true;
}

bool timedMetadata(Owner const& owner, Metadata& out) {
    auto start = Clock::now();
    auto ok = metadata(owner, out);
    renderEvaluation.metrics.metadataMs += milliseconds(start);
    return ok;
}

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
    ++renderEvaluation.metrics.formats;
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
    mce::ClientResourcePointer<dragon::ResolvedTextureResource> const** resolved,
    model::SkinTextureResourceKind* kind) noexcept {
    __try {
        if (resource->valueless_by_exception()) { *kind = model::SkinTextureResourceKind::Invalid; return true; }
        if (std::holds_alternative<std::monostate>(*resource)) { *kind = model::SkinTextureResourceKind::Empty; return true; }
        if (std::holds_alternative<mce::Texture>(*resource)) {
            *kind = model::SkinTextureResourceKind::Direct;
            return true;
        }
        *resolved = std::get_if<mce::ClientResourcePointer<dragon::ResolvedTextureResource>>(resource);
        *kind = *resolved ? model::SkinTextureResourceKind::Resolved : model::SkinTextureResourceKind::Invalid;
        return true;
    } __except (GetExceptionCode() == EXCEPTION_ACCESS_VIOLATION
        || GetExceptionCode() == EXCEPTION_IN_PAGE_ERROR ? EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_SEARCH) {
        ++sehIntercepts; return false;
    }
}

bool textureHandle(BedrockTextureData const& data, RenderSkinTexture& out) {
    auto& probe = out.handleEvidence;
    using Block = mce::ResourceBlockTemplate<TextureResource>;
    std::shared_ptr<Block> block;
    SharedHeader header{};
    probe.outerHeaderRead = copy(&header, &data.mClientTexture->mResourcePointerBlock, sizeof(header));
    if (!probe.outerHeaderRead) return false;
    probe.outerBlockPresent = header.object && header.control;
    if (!probe.outerBlockPresent) return false;
    if (!retainChecked(block, &data.mClientTexture->mResourcePointerBlock)) return false;
    probe.outerBlockRetained = true;
    uintptr_t resource = 0;
    probe.outerTrackerRead = field(block.get(), offsetof(Block, mTrackingBlock)
        + offsetof(mce::PerFrameHandleTracker, mIsValid), probe.outerTrackerRaw);
    if (!probe.outerTrackerRead || probe.outerTrackerRaw != 1) return false;
    probe.resourcePointerRead = field(block.get(), offsetof(Block, mResource), resource);
    if (!probe.resourcePointerRead) return false;
    probe.resourcePresent = resource != 0;
    if (!probe.resourcePresent) return false;
    probe.resourceReadable = readable(reinterpret_cast<void const*>(resource), sizeof(TextureResource));
    if (!probe.resourceReadable) return false;
    mce::ClientResourcePointer<dragon::ResolvedTextureResource> const* resolved = nullptr;
    probe.sdkVariantSize = static_cast<uint16_t>(sizeof(TextureResource));
    probe.rawRead = copy(probe.raw, reinterpret_cast<void const*>(resource), sizeof(probe.raw));
    {
        skinmemory::ReadMeasurement measurement;
        probe.variantRead = resourceLeaf(reinterpret_cast<TextureResource const*>(resource), &resolved, &probe.resourceKind);
    }
    if (!probe.variantRead || (probe.resourceKind != model::SkinTextureResourceKind::Direct
        && probe.resourceKind != model::SkinTextureResourceKind::Resolved)) return false;
    if (resolved) {
        using ResolvedBlock = mce::ResourceBlockTemplate<dragon::ResolvedTextureResource>;
        std::shared_ptr<ResolvedBlock> resolvedBlock;
        probe.resolvedHeaderRead = copy(&header, &resolved->mResourcePointerBlock, sizeof(header));
        if (!probe.resolvedHeaderRead) return false;
        probe.resolvedBlockPresent = header.object && header.control;
        if (!probe.resolvedBlockPresent || !retainChecked(resolvedBlock, &resolved->mResourcePointerBlock)) return false;
        probe.resolvedBlockRetained = true;
        probe.resolvedTrackerRead = field(resolvedBlock.get(), offsetof(ResolvedBlock, mTrackingBlock)
            + offsetof(mce::PerFrameHandleTracker, mIsValid), probe.resolvedTrackerRaw);
        if (!probe.resolvedTrackerRead || probe.resolvedTrackerRaw != 1) return false;
        probe.resolvedResourceRead = field(resolvedBlock.get(), offsetof(ResolvedBlock, mResource), resource);
        if (!probe.resolvedResourceRead) return false;
        probe.resolvedResourcePresent = resource != 0;
        if (!probe.resolvedResourcePresent) return false;
    }
    // Guard the typed native copy, then replace its block with the validated
    // retained block. No byte-cast object is allowed to reach renderMesh.
    alignas(mce::ClientTexture) unsigned char storage[sizeof(mce::ClientTexture)]{};
    auto held = reinterpret_cast<mce::ClientTexture*>(storage);
    {
        skinmemory::ReadMeasurement measurement;
        probe.copySucceeded = retainTexture(storage, &data.mClientTexture.get());
    }
    if (!probe.copySucceeded) return false;
    SharedHeader copied{}, expected{};
    std::memcpy(&copied, &held->mResourcePointerBlock, sizeof(copied));
    std::memcpy(&expected, &block, sizeof(expected));
    probe.copyIdentityMatches = copied == expected;
    if (!probe.copyIdentityMatches) {
        // Native publication raced the copy. Do not destroy an unverified block;
        // quarantine this partial reference and disable binding via the fault gate.
        ++snapshotRejects;
        return false;
    }
    held->mResourcePointerBlock = std::move(block);
    out.handle.emplace(std::move(*held));
    held->~ClientTexture();
    probe.handleConstructed = out.handle.has_value();
    return model::skinHandleRejection(probe) == nullptr;
}
} // namespace

void armSkinDiagnostics(int count) {
    std::lock_guard lock(sourceMutex);
    diagnosticRemaining = std::clamp(count, 0, 64);
    diagnosticUntil = Clock::now() + std::chrono::seconds(30);
    diagnosticKey.clear(); diagnosticOwner.reset();
    ++diagnosticRequest;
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

static void evaluateNativeSkinTexture(RenderSkinTexture& out, ClientSkinInfoData const* info,
    bool valid, bool dirty, bool animatedEmpty, uint64_t world) {
    auto expectedWidth = out.width, expectedHeight = out.height;
    out.texture.reset(); out.handle.reset();
    out.handleEvidence = {};
    model::ArmSkinEvidence evidence;
    evidence.associated = true;
    // Our classic mesh needs no native geometry resource; publication is gated by
    // the info's valid/dirty flags and the actual color texture below.
    evidence.initialized = evidence.geometryPresent = true; evidence.loadingGeometry = false;
    evidence.valid = valid != 0; evidence.dirty = dirty != 0;
    evidence.unsupported = !animatedEmpty; evidence.arm = static_cast<model::SkinArmSize>(out.armRaw);
    evidence.geometry = out.geometry;
    std::shared_ptr<BedrockTextureData> data;
    if (!evidence.valid || evidence.dirty || evidence.unsupported) {
        out.reason = model::selectArmSkin(evidence).reason; return;
    }
    SharedHeader textureHeader{};
    auto& handleProbe = out.handleEvidence;
    handleProbe.attempted = true;
    auto textureSource = &info->mSkinTexture->mBedrockTextureData;
    if (!copy(&textureHeader, textureSource, sizeof(textureHeader))) {
        out.reason = "texture-owner-unreadable"; failLayout(); return;
    }
    handleProbe.textureObjectPresent = textureHeader.object != 0;
    if (!textureHeader.object) { out.reason = "texture-pending"; return; }
    if (!retainChecked(data, textureSource)) { out.reason = "texture-owner-unreadable"; failLayout(); return; }
    handleProbe.dataRetained = true;
    uint8_t missing = 0, load = 0;
    if (!field(data.get(), offsetof(BedrockTextureData, mTextureDescription) + offsetof(mce::TextureDescription, mWidth), out.width)
        || !field(data.get(), offsetof(BedrockTextureData, mTextureDescription) + offsetof(mce::TextureDescription, mHeight), out.height)
        || !field(data.get(), offsetof(BedrockTextureData, mIsMissingTexture), missing)
        || !field(data.get(), offsetof(BedrockTextureData, mTextureLoadState), load) || missing > 1) {
        out.reason = "texture-layout-selfcheck-failed"; failLayout(); return;
    }
    evidence.width = out.width; evidence.height = out.height;
    evidence.loaded = (load & static_cast<uint8_t>(TextureLoadState::LoadedBit)) != 0;
    evidence.missing = missing == static_cast<uint8_t>(IsMissingTexture::Yes);
    handleProbe.loadRaw = load;
    handleProbe.loaded = evidence.loaded; handleProbe.missing = evidence.missing;
    handleProbe.descriptorValid = out.width == expectedWidth && out.height == expectedHeight
        && model::classicSkinTextureSize(out.width, out.height);
    if (out.width != expectedWidth || out.height != expectedHeight) { out.reason = "texture-size-mismatch"; return; }
    auto queryBefore = queryIntercepts.load(), sehBefore = sehIntercepts.load(), snapshotBefore = snapshotRejects.load();
    // Successful metadata still needs current native publication checks. Failed
    // publication is cached by the caller for 500ms; old handles are never reused.
    if (evidence.loaded && !evidence.missing) evidence.handle = textureHandle(*data, out);
    if (queryIntercepts.load() != queryBefore || sehIntercepts.load() != sehBefore || snapshotRejects.load() != snapshotBefore) {
        out.reason = "texture-handle-unreadable"; out.handle.reset(); failLayout(); return;
    }
    auto selection = model::selectArmSkin(evidence);
    out.reason = selection.reason;
    if (updatesInProgress.load() || revision.load() != out.revision || shooter::worldToken() != world) {
        out.reason = "skin-update-during-selection"; out.handle.reset(); return;
    }
    if (selection.native) out.texture = std::move(data);
    else out.handle.reset();
    return;
}

static RenderSkinTexture evaluateRenderSkinTexture(IClientInstance& client, LocalPlayer& player) {
    RenderSkinTexture out;
    auto world = shooter::worldToken();
    if (!world || !shooter::ownsClient(&client) || client.getLocalPlayer() != &player) {
        out.reason = "inactive-or-other-player"; return out;
    }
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
    if (!timedMetadata(localOwner, local)) { out.reason = "local-layout-selfcheck-failed"; failLayout(); return out; }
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
        || !owner(&info->mSkin.get(), storedOwner) || !timedMetadata(storedOwner, stored)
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
    evaluateNativeSkinTexture(out, info, valid != 0, dirty != 0, animatedEmpty, world);
    return out;
}

SkinEvaluationMetrics skinEvaluationMetrics() { return renderEvaluation.metrics; }
void recordSkinEvaluationCallSite(double elapsed) { renderEvaluation.metrics.callSiteMs += elapsed; }
void releaseRenderSkinTexture() {
    renderEvaluation.result.handle.reset();
    renderEvaluation.result.texture.reset();
    renderEvaluation.result.skinOwner.reset();
}

static RenderSkinTexture const& refreshCachedSkinTexture(RenderEvaluationCache& cache,
    IClientInstance& client, LocalPlayer& player, model::SkinEvaluationKey const& key,
    uint64_t now, model::SkinEvaluationWork work) {
    auto world = key.world;
    ++cache.metrics.lockAttempts;
    auto lockStart = Clock::now();
    std::unique_lock lock(sourceMutex, std::try_to_lock);
    cache.metrics.lockMs += milliseconds(lockStart);
    auto& unavailable = cache.unavailable;
    if (!lock.owns_lock()) { ++cache.metrics.lockBusy; unavailable.reason = "skin-evaluation-busy"; return unavailable; }
    // An observer may have invalidated the ticket while acquiring the lock.
    if (revision.load() != key.revision || updatesInProgress.load()) {
        cache.policy.invalidate(); unavailable.reason = "skin-observer-updating"; return unavailable;
    }
    if (work == model::SkinEvaluationWork::RevalidateNative) {
        ++cache.metrics.nativeChecks;
        uint8_t valid = 0, dirty = 1;
        if (!cache.info || !observersReady.load() || !layoutHealthy || renderThread != std::this_thread::get_id()
            || !field(cache.info, offsetof(ClientSkinInfoData, mValid), valid) || valid > 1
            || !field(cache.info, offsetof(ClientSkinInfoData, mIsDirty), dirty) || dirty > 1) {
            releaseRenderSkinTexture(); cache.result.handleEvidence = {};
            failLayout(); cache.policy.publish(key, now, false); cache.result.reason = "info-layout-selfcheck-failed";
            ++cache.state; return cache.result;
        }
        auto oldProbe = cache.result.handleEvidence;
        auto oldReason = cache.result.reason;
        evaluateNativeSkinTexture(cache.result, cache.info, valid != 0, dirty != 0, true, world);
        if (oldProbe != cache.result.handleEvidence || oldReason != cache.result.reason) ++cache.state;
        if (!cache.result.texture) cache.policy.publish(key, now, false);
    } else {
        ++cache.metrics.fullEvaluations;
        auto result = evaluateRenderSkinTexture(client, player);
        if (!sameDecision(cache.result, result) || cache.policy.key.world != world) ++cache.state;
        cache.result = std::move(result);
        cache.info = candidateInfo;
        cache.policy.publish(key, now, cache.result.texture != nullptr);
    }
    auto current = key;
    if (!localIdentity(&player, current) || current != key || shooter::worldToken() != world
        || revision.load() != key.revision || updatesInProgress.load()) {
        releaseRenderSkinTexture(); cache.policy.invalidate();
        unavailable.reason = "skin-update-during-selection"; return unavailable;
    }
    return cache.result;
}

RenderSkinTexture const& findRenderSkinTexture(IClientInstance& client, LocalPlayer& player) {
    auto& cache = renderEvaluation;
    auto start = Clock::now();
    ++cache.metrics.calls;
    struct Finish {
        RenderEvaluationCache& cache;
        Clock::time_point start;
        uint64_t reads = skinmemory::readCalls;
        uint64_t queries = skinmemory::queryCalls;
        double readMs = skinmemory::readMilliseconds;
        bool measuring = skinmemory::measureReads;
        Finish(RenderEvaluationCache& c, Clock::time_point s) : cache(c), start(s) { skinmemory::measureReads = true; }
        ~Finish() {
            skinmemory::measureReads = measuring;
            cache.metrics.totalMs += milliseconds(start);
            cache.metrics.readCalls += skinmemory::readCalls - reads;
            cache.metrics.queryCalls += skinmemory::queryCalls - queries;
            cache.metrics.protectedReadMs += skinmemory::readMilliseconds - readMs;
        }
    } finish(cache, start);
    auto world = shooter::worldToken();
    auto& unavailable = cache.unavailable;
    if (!world || !shooter::ownsClient(&client) || client.getLocalPlayer() != &player) {
        cache.policy.invalidate(); unavailable.reason = "inactive-or-other-player"; return unavailable;
    }
    model::SkinEvaluationKey key{world, revision.load(), reinterpret_cast<uintptr_t>(&client),
        reinterpret_cast<uintptr_t>(&player)};
    if (!localIdentity(&player, key)) {
        cache.policy.invalidate(); unavailable.reason = "local-owner-unreadable"; return unavailable;
    }
    auto now = static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::milliseconds>(start.time_since_epoch()).count());
    RenderSkinTexture const* selected = &cache.result;
    auto work = model::evaluateSkinWhenNeeded(cache.policy, key, now, [&](model::SkinEvaluationWork next) {
        selected = &refreshCachedSkinTexture(cache, client, player, key, now, next);
    });
    if (work == model::SkinEvaluationWork::CachedFallback) ++cache.metrics.cacheHits;
    return *selected;
}

void diagnoseArmSkin(RenderSkinTexture const& skin, uint64_t world) {
    auto& cache = renderEvaluation;
    auto currentRevision = revision.load();
    if (cache.diagnosticSource != &skin || cache.diagnosticReason != skin.reason
        || cache.diagnosticWorld != world || cache.diagnosticRevision != currentRevision) {
        ++cache.state;
        cache.diagnosticSource = &skin; cache.diagnosticReason = skin.reason;
        cache.diagnosticWorld = world; cache.diagnosticRevision = currentRevision;
    }
    auto request = diagnosticRequest.load();
    if (!model::skinDiagnosticNeedsWork(cache.state, cache.loggedState, request, cache.handledRequest)) return;
    auto now = Clock::now();
    if (request == cache.handledRequest && now < cache.nextDiagnosticCheck) return;
    ++cache.metrics.lockAttempts;
    auto lockStart = Clock::now();
    std::unique_lock lock(sourceMutex, std::try_to_lock);
    cache.metrics.lockMs += milliseconds(lockStart);
    if (!lock.owns_lock()) {
        ++cache.metrics.lockBusy;
        cache.nextDiagnosticCheck = now + std::chrono::milliseconds(500);
        return;
    }
    auto diagnosticStart = Clock::now();
    struct DiagnosticTimer {
        Clock::time_point start;
        ~DiagnosticTimer() { renderEvaluation.metrics.diagnosticMs += milliseconds(start); }
    } timer{diagnosticStart};
    if (cache.snapshotState != cache.state || request != cache.handledRequest) {
        auto formatStart = Clock::now();
        auto const& probe = skin.handleEvidence;
        auto handleStep = model::skinHandleRejection(probe);
        ++cache.metrics.formats;
        auto handleText = fmt::format("step={} attempted={} textureObjectPresent={} dataRetained={} descriptorValid={} loaded={} missing={} loadRaw={} outerHeaderRead={} outerBlockPresent={} outerBlockRetained={} outerTrackerRead={} outerTrackerRaw={} resourcePointerRead={} resourcePresent={} resourceReadable={} variantRead={} resourceKind={} resolvedHeaderRead={} resolvedBlockPresent={} resolvedBlockRetained={} resolvedTrackerRead={} resolvedTrackerRaw={} resolvedResourceRead={} resolvedResourcePresent={} copySucceeded={} copyIdentityMatches={} handleConstructed={} retry=failure-500ms-or-invalidation bgfxHandleValid=unavailable sdkVariantSize={} sizeofTexture={} sizeofClientPtr={} rawRead={} raw={}",
            handleStep ? handleStep : "ready", probe.attempted, probe.textureObjectPresent, probe.dataRetained,
            probe.descriptorValid, probe.loaded, probe.missing, probe.loadRaw, probe.outerHeaderRead, probe.outerBlockPresent,
            probe.outerBlockRetained, probe.outerTrackerRead, probe.outerTrackerRaw, probe.resourcePointerRead, probe.resourcePresent,
            probe.resourceReadable, probe.variantRead, model::skinTextureResourceKindName(probe.resourceKind),
            probe.resolvedHeaderRead, probe.resolvedBlockPresent, probe.resolvedBlockRetained, probe.resolvedTrackerRead,
            probe.resolvedTrackerRaw, probe.resolvedResourceRead, probe.resolvedResourcePresent, probe.copySucceeded, probe.copyIdentityMatches,
            probe.handleConstructed, probe.sdkVariantSize, sizeof(mce::Texture),
            sizeof(mce::ClientResourcePointer<dragon::ResolvedTextureResource>), probe.rawRead,
            probe.rawRead ? model::skinRawBytesHex(probe.raw, probe.rawBytes) : std::string("unreadable"));
        ++cache.metrics.formats;
        auto metadataText = fmt::format("world={} reason={} size={}x{} strict={} widthSource={} armRaw={} slim={} geometry={} local=[{}] stored=[{}] handle=[{}]",
            world, skin.reason, skin.width, skin.height, skin.strict, skin.widthSource, skin.armRaw, skin.slim, skin.geometry,
            metadataDiagnostic(skin.metadata, skin.metadataRead, skin.metadataDecision),
            metadataDiagnostic(skin.storedMetadata, skin.storedMetadataRead, skin.storedMetadataDecision), handleText);
        lastMetadataDiagnostic = metadataText;
        cache.diagnosticText = std::to_string(world) + ':' + skin.fullId + ':' + skin.reason
            + ':' + std::to_string(skin.width) + 'x' + std::to_string(skin.height) + ':' + metadataText;
        cache.snapshotState = cache.state;
        cache.metrics.formatMs += milliseconds(formatStart);
    }
    auto const& key = cache.diagnosticText;
    bool explicitLog = diagnosticRemaining && now <= diagnosticUntil && key != diagnosticKey;
    bool automaticLog = key != automaticKey && now >= nextAutomaticLog;
    cache.handledRequest = request;
    if (!explicitLog && !automaticLog) {
        if (key == automaticKey) cache.loggedState = cache.state;
        else cache.nextDiagnosticCheck = nextAutomaticLog;
        return;
    }
    if (explicitLog) { --diagnosticRemaining; diagnosticKey = key; }
    automaticKey = key; nextAutomaticLog = now + std::chrono::seconds(2);
    cache.loggedState = cache.state;
    cache.nextDiagnosticCheck = {};
    ++cache.metrics.formats;
    logger().info("[arm-skin] path=update-observer-single-info world={} source={} reason={} class={} size={}x{} slim={} armRaw={} ready={} hooksUpdate={} hooksDtor={} selfcheck={} lifecycle={} candidateGeneration={} candidate={} revocations={} observations={} dtorCalls={} revision={} vqIntercepts={} sehIntercepts={} snapshotRejects={} geometry={} {}",
        world, skin.texture ? "native" : "default", skin.reason, model::skinFallbackClass(skin.reason),
        skin.width, skin.height, skin.slim, skin.armRaw, skin.handle.has_value(), hooked, lifetimeHooked, layoutHealthy,
        lifetimeGeneration, candidateGeneration, candidateInfo != nullptr, candidateRevocations, observations.size(), destructorCalls,
        skin.revision, queryIntercepts.load(), sehIntercepts.load(), snapshotRejects.load(), skin.geometry, lastMetadataDiagnostic);
}
} // namespace tacz::client::render
