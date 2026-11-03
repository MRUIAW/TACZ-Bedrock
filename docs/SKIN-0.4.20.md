# Classic player arms — 0.4.20

Implemented for Minecraft Windows 1.26.51.01 / LeviLamina 26.51.9;
**live test failed: native skins never bind; thread/publication investigation blocked**.
The active client SDK is package
`f04924d4f7ae4527a4fb879ce97dfc54`. No additional native hook was introduced.

## Selection and ownership

`GunRenderer`'s existing owning `renderFirstPerson` pass supplies its
`IClientInstance` and exact `getLocalPlayer()`. `SkinTextureSource` reads
`Player::mSkin`, then its typed `SerializedSkinRef::mSkinImpl`. Before accessing
`ThreadOwner::mObject`, require an initialized marker for the current thread.
An unset/different thread, missing owner, or empty full ID selects default arms.

The typed route is const `client.getServerData()` ->
`Minecraft::getEntityRegistry()` -> const `EntityRegistry::mRegistry` -> existing
`ClientSkin` storage. The const view does not create storage and skips tombstones.
This is a skin-resource registry, not a component lookup on the player entity.

Every enumerated serialized owner must be readable on this thread. Exact full-ID
equality and shared-control-block identity must agree. Zero/multiple matches,
owner/ID disagreement, nonpositive reference count, subclient mismatch, or
conflicting stored/current arm metadata selects default immediately. The owner
and subclient checks are conservative restrictions: native full-ID reuse alone
does not prove that all clone or split-screen paths preserve them. A readable
unrelated entry is skipped; an unreadable entry makes uniqueness uncertain.

There is no one-second probe, event snapshot lookup, or cross-frame native skin
cache. Each draw starts with an empty result and reacquires current resources.
An update in progress or observer revision change rejects the selection.
The copied `ClientTexture` and shared `BedrockTextureData` live only through the
synchronous arm submission. TACZ never unloads the engine's skin texture.

## Readiness and supported layouts

All checks must pass before binding the native color texture:

- Unique association with the current local player as above.
- `ClientSkin::mInitialized`, no `mIsLoadingGeometry`, non-null geometry owner.
- Current and stored skins reject Persona pieces, custom geometry JSON,
  animation metadata/images; reject animated native texture arrays.
- `ClientSkinInfoData::mValid`, non-null color `mBedrockTextureData`, LoadedBit,
  non-missing texture, and supported dimensions.
- The typed `ClientTexture::mResourcePointerBlock` has an atomic valid marker,
  non-null typed `mResource`, and a non-monostate texture variant. A resolved
  texture variant additionally needs its valid block and non-null resource.

The SDK declares `ResourceBlockTemplate::get()` without a linkable template
definition. Read its public, complete typed `mResource` instead; no layout shim,
raw offset, placeholder cast, custom template definition, or RVA is used.

`ArmSizeType::Slim` must agree with `geometry.humanoid.customSlim`;
`Wide` must agree with `geometry.humanoid.custom`. Unknown, Count, invalid values,
empty names and conflicts are rejected. Dimensions never determine arm width.
Alex is the fallback only for this confirmed Slim pair; otherwise Steve.

Square 64x64 and 128x128 atlases share normalized modern UVs. A 64x32 legacy
atlas falls back because the existing left-arm/sleeve islands require the lower
half. Larger/arbitrary atlases are unsupported. Existing cubes retain 3/4-pixel
width, 12-pixel height, 4-pixel depth and the inflated conventional sleeve.
Left base/sleeve origins are (32,48)/(48,48); right are (40,16)/(40,32), in 64-unit
atlas coordinates. Base/sleeve materials and all TACZ animation matrices remain.

Default PNGs are read from the installed game's vanilla skin pack as before;
they are not distributed. Only TACZ-owned fallback textures are cached/unloaded.
If the installed fallback itself cannot load, defer arms instead of reusing any
old native texture. An unchanged fallback needs no repeated decode/upload.

## Lifecycle, diagnostics and thread boundary

World exit (including a world in which no gun was drawn), mod disable,
dimension change and the existing render resource/pipeline/pack generation
release path clear source thread/diagnostic state. Existing arm GPU resources
are released through their original owner. No skin query runs from menu events
or a polling worker. Runtime player/account/skin changes cannot reuse a previous
native result because native results are local to each draw.

`/taczskin diag 16` arms at most 16 decision changes for 30 seconds; counts 1..64
are accepted and `0` stops. Log source default/native, slim/wide, dimensions and
fallback reason. Stable decisions do not repeat merely because an unrelated
observer update increments the revision. Lifecycle clear cancels diagnostics;
re-arm after a world/backend/dimension transition. GPU/performance messages that
predate this feature retain their existing one-time/bounded behavior.

The existing `updateSkin` observer increments atomic revision/in-progress
markers and records only its current thread ID and a TACZ-owned update count;
it retains no menu skin, texture snapshot or image pixels, and
holds no TACZ lock across native engine work. Those atomics detect observed
updates; **they are not a lock or proof of synchronization for every registry,
geometry or texture mutation**. ThreadOwner checks are likewise prerequisites,
not a locking contract. This implementation follows the requested synchronous
owning render-phase policy; engine phase ownership and final texture publication
remain unproven by the static evidence. A successful build/unit test must not be
described as proof of those contracts. No new completion hook is assumed.

## Live failure and diagnostic follow-up

The hi2 test of `da44262` produced only `source=default layout=wide size=0x0
reason=skin-owner-thread-unverified revision=47`. This return precedes registry
lookup. It proves rejection by the owner gate, not a texture or registry failure.
Older log samples reported `skin-owner-uninitialized` while update/render Windows
thread IDs agreed (for example both 84120). An unset marker alone therefore does
not establish that those threads differ. Current logs lacked that distinction.

The follow-up preserves the owner gate and all texture selection behavior. It
adds `ownerScope=local|registry|none`, `ownerState=missing|uninitialized|
different-thread|current-thread|not-checked`, and thread hashes to the existing
bounded `/taczskin diag` log. Hashes are process-local correlation values; hash
equality is not an ownership/synchronization proof. `lastGlobalUpdateSameRender`
uses actual thread-ID equality. The observer is global: its last update can be
for a menu/remote/other skin, so this is not per-player attribution. Lifecycle
clear forgets its last thread ID; the update count is cumulative. Unchanged
revision/count alone does not trigger another log. No new skin-object/marker
reads are introduced in the observer, and diagnostics never inspect `mObject`.
The guard's existing initialized/thread reads now also label its outcome; the
owner thread hash is zero when missing/uninitialized and the ID is not read.

Native evidence collected read-only in this follow-up:

| Source | Observation | What remains unproven |
| --- | --- | --- |
| Active SDK `ThreadOwner.h` / `ThreadOwnerBase.h` | Object plus initialized/thread/check-index markers; no exposed lock/accessor; base is empty | Who sets/checks markers, whether release/lazy checking is involved, and who may access the object |
| Windows updateSkin 0x141404DC0; Education 0x103A2FF40 | Copies serialized shared ownership and directly accesses serialized fields; no visible lock/marker check in those functions | Caller ownership contract; arbitrary render-thread access is not authorized by direct native access |
| Education wrapper constructor 0x109A47410 and initializer 0x109A6E110 | Allocation/zero initialization and serialized-field construction; no visible thread initialization in that path | Windows wrapper marker layout/initialization or all native construction/access paths |
| Windows helper 0x14264DD80 | Copies CPU image fields/blob into serialized skin | It is not final GPU texture publication |
| Education valid getter 0x103A30110 | Returns a byte flag | Not a locking accessor or texture-ready boundary |

`mDefaultMeshName`, ClientSkin initialization/loading/geometry fields, and the
ClientSkinInfoData/BedrockTexture color-handle chain are outside guarded
`mObject`. They still have no established safe publication/read phase here.
`mDefaultMeshName` was empty in historical samples and is not authoritative
classic admission. `GeometryPtr` is a placeholder; ActorResourceDefinition
maps/getters do not establish the exact player's currently selected geometry,
classic-only eligibility or resource synchronization. None can yet replace the
guarded Slim/Wide + exact classic-geometry checks safely.

A potential design needs an immutable classic-admission/identity snapshot
published from a verified owner phase, plus a verified render-owned current GPU
resource and readiness boundary. The existing observer is too early to prove
final geometry/GPU publication; its atomics and a TACZ mutex cannot synchronize
native writers. No feature fix or new hook is implemented. Further research
must prove that contract using existing hooks, or a separately authorized hook
at a verified publication boundary would be required. Live diagnostics can
classify this failure but cannot themselves prove thread safety.

For a diagnostic build, enter a world and hold a gun, run `/taczskin diag 16`,
then draw the arms. Re-arm after each skin/world/backend change; `diag 0` stops.
Inspect hi2 `logs/latest.log` lines containing `[arm-skin]`, especially
`ownerScope`, `ownerState`, `ownerThreadHash`, `renderThreadHash`,
`updateObserved`, `lastGlobalUpdateThreadHash` and `lastGlobalUpdateSameRender`.
Try classic wide and slim and a skin change. Defaults remain expected while
the contract is unresolved; a matching update/render ID does not justify
bypassing an unset/different owner marker. No deployment or game launch was
performed in this follow-up.

Only the task-owned Education session `skinthread-own` was opened and closed
with `save:false`; no other session was queried, saved or closed. All addresses
are research citations, never implementation offsets. Version stays 0.4.20.

Follow-up validation: server and client x64 Release builds passed; the merged
baseline's existing suite passed **434 tests / 1,244,523 assertions**, zero
failures/skips. No new tests were added for logging-only changes. Client Release
configuration remains active with the required SDK hash. These checks do not
prove native thread safety or skin binding; live diagnostic testing is pending.

## Evidence and Java comparison

| Evidence | Established | Limit |
| --- | --- | --- |
| Windows `createOrUpdate` 0x14448DC70; Education `sub_102180AD0`, helper 0x10218C5A0 | ClientSkin storage hash 0x83B213AB; exact serialized full-ID byte match, reuse/refcount | Education is 1.26.33 Mach-O; addresses never port to Windows |
| Windows `_updateClientSkin` 0x14448A6B0, `updateSkin` 0x141404DC0; active client headers | Typed ClientSkin/info/color-owner chain, 0x160 entry cross-check | Windows/header evidence only for these lifecycle details |
| Historical 0.3.13 runtime report | 7 expired weak snapshots, 8 empty/unverified mesh-name rejections, 0 native binds | Old implementation; no 0.4.20 runtime acceptance |
| Existing Java `RenderHelper.renderFirstPersonArm`, PlayerModelMixin and functional hand renderers | Vanilla PlayerRenderer arm+sleeve delegation under TACZ gun transforms | No blanket custom 3D layer compatibility claim |

All addresses above are research citations only; implementation uses typed APIs.
No IDA session was opened, saved or closed while finishing the initial
implementation; the later owned-session investigation is recorded above.

The user-approved Option A is the divergence from Java: existing classic cubes
sample the engine's current color atlas instead of invoking vanilla PlayerRenderer.
Persona, custom 3D layers, animated pieces, cape/armor visibility and native-arm
experiments are excluded. Conservative rejection uses the approved default policy;
it does not attempt to reproduce unknown native conflict or subclient semantics.

## Validation and live checklist

Synthetic policy tests cover shared ownership/full-ID agreement, every readiness
gate independently, slim/wide conflicts/invalid enums, 64/128 normalized layout,
legacy/unsupported rejection, A -> B -> A, pending transitions and withdrawn
resources. Existing synthetic arm tests cover UV islands, sleeve inflation and
gun transform preservation. Initial validation passed 432 tests / 1,244,510 assertions (including
five new synthetic skin-policy cases). The existing full suite uses an ignored
local copy of the authorized read-only Java reference resources; new skin tests
use synthetic data only. The initial implementation did not launch the game;
the subsequent user live test failed as recorded above.
Server and client x64 Release builds both pass. Client configuration is left
active. Release metadata is synchronized at 0.4.20; changed working files retain
CRLF line endings and documentation is UTF-8 without BOM.

- [ ] Enter a world with a skin still loading: default arms, never another user's.
- [ ] Own classic wide and slim skins, left/right base and transparent sleeves;
  repeat with 64 and 128 atlases. Diagnostics must show native for supported skins.
- [ ] Change skin A -> B -> A while holding a gun; default during unresolved
  frames, then current skin; no previous skin flash. Repeat across accounts.
- [ ] Unsupported Persona/custom/animated/legacy skin: immediate Steve/Alex.
- [ ] Exit/rejoin, another world, dimension change and resource/backend reload:
  no stale texture, crash, menu query, or retained diagnostic budget.
- [ ] Normal/deferred/RTX: base and sleeve transparency, lighting, ADS, reload,
  inspect, shooting and both arm/gun animation match the preceding release.
- [ ] Stable selection produces one state log; readiness regression selects
  default immediately; `diag 0` and 30-second/64-change bounds stop output.
