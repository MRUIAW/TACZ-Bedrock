# Classic player arms — 0.4.20

2026-11-05 follow-up: [0.4.24 SDK/Windows recheck](SKIN-0.4.24.md).
The named ClientSkin fields already existed here; four blocking types remain empty.
Binding is still blocked. 0.4.24 adds a dirty/publication readiness rejection only.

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

## Authorized owner/publication investigation — 2026-11-04

The user authorized investigating and implementing a **verified** owner-phase /
publication hook, conditional on proving its contract. The starting worktree was
clean at `34907cf`; no interrupted implementation was present. That attempt did
not implement a hook or change admission: the contract was unproven and the
permitted native database was occupied. The authorized dedicated-copy follow-up
below resolves database access and records newly inspected native evidence.

The user kept holding a gun and re-armed diagnostics after every skin change;
all arms remained Steve. The user-supplied November 4, 00:14 log samples report
local `uninitialized` at revisions 11/77 and `different-thread` at 27/43/95.
Render/global-update hash was `412704397966770426`; owner hashes were
`16411426146695429603` or `15706390998025020680`. These are supplied observations,
not a new live trace. The explicit different-thread state establishes rejection
by the existing thread-ID comparison in those samples. Neither hash correlation
nor the last global callback identifies the owner phase of the current skin.

Re-read the real client SDK under package
`f04924d4f7ae4527a4fb879ce97dfc54/include/mc`:

| Candidate / exact SDK source | Established | Missing evidence required before a hook |
| --- | --- | --- |
| `util/ThreadOwner.h:10–19`; `deps/application/common/utility/ThreadOwnerBase.h:7` | Object plus thread markers; deleted construction/copy; no exposed lock/accessor, empty base | Native marker initialization/checking and exclusive access to this exact serialized owner |
| `world/actor/player/SerializedSkinRef.h:79–123` | Assignment and separate full-ID, arm-size, resource-patch, geometry, animation and Persona setters | Freeze/copy-on-write or ordering that prevents subsequent native writes during a metadata copy; `const&` and shared ownership alone do not establish it |
| `client/components/ClientSkinSystem.h:49–70` | Typed `_updateClientSkin` and `createOrUpdate`, with explicit client, serialized input and geometry callback | Per-player input provenance, serialized owner access, callback lifetime/cancellation, and native writer ordering |
| `client/model/GeometryGroup.h:56–77` | Async model load, a named main-thread callback, and a separate post-load fixup | Exact callback body/caller, relation to serialized owner, final color texture publication, and cancellation on reload/shutdown |
| `client/components/ClientSkinSystem.h:79–89`; `client/renderer/FrameUpdateContext.h:5` | `frameUpdate` takes context by reference and a client; reload/remove/shutdown exist; context is an empty SDK placeholder | Caller scheduling, exclusion of native registry/texture writers and handoff to first-person render; a method name is not a phase contract |
| `client/components/ClientSkin.h:19–24`; `deps/minecraft_renderer/renderer/BedrockTextureData.h:16–20` | Initialized/loading/reference fields, geometry owner, color handle and load-state fields | A synchronized current-resource publication boundary and a generation that prevents late completion from reviving a prior player/world/resource |

Two read-only `idb_list()` calls exposed existing session `c2b17fcc`, worker
91640, created `2026-11-03T22:09:44.556097`, for the sole authorized file
`C:/Users/MRUIAW/AppData/Local/Temp/opencode/ida-tacz/minecraft-edu.i64`.
This continuation did not create that session. The tool's `owned`/`adopted`
flags describe supervisor ownership, not ownership by this investigation.
`idb_open` explicitly reuses an already-open path and ignores a preferred session
ID there, so it cannot establish a separate task-owned session in this state.
No open/decompile/read/save/close was attempted against it; no second copy or
other IDB was used in that attempt. Sessions opened/closed/saved then: **zero**.

The next native evidence must connect the exact incoming skin's owner access
through `createOrUpdate` / `_updateClientSkin` and its geometry completion closure
to the render publication phase, including resource reload, shutdown and late
callbacks. Previously recorded Education addresses `0x102180AD0`,
`0x10217D5E0`, `0x103A2FF40` are research leads, not newly inspected evidence or
Windows hook addresses. SDK signatures alone do not prove that chain. No
callback wrapping, placeholder-by-value ABI, secondary-base cast, RVA hook,
CPU upload or native-arm experiment was added. Existing signatures remain
statically checked and existing menu/world/resource invalidation is unchanged.

Validation: server and client x64 Release builds passed (37.891 s / 43.219 s).
The full suite passed **434 tests / 1,244,523 assertions**, zero failures/skips;
the focused five synthetic skin cases passed all 71 assertions. The first full
run exceeded a 60-second tool limit and was not counted; the completed background
rerun supplies the full result. Client Release remains active with the required
SDK hash. These builds compile the unchanged existing signature assertions.
No new synthetic hook tests were added without an implemented contract;
the existing synthetic tests exercise policy, not native synchronization.
Repeating in-game diagnostic steps cannot discharge these proof obligations.
After a verified implementation, use the live checklist below, re-arming
`/taczskin diag 16` after each transition and requiring `source=native` for
supported current classic skins. This continuation has no new binding behavior
to validate. No deployment, game start/stop, push, merge or ROADMAP edit.

## Dedicated-copy native investigation — 2026-11-04

**Result: contract still incomplete; no binding fix or new hook.** Database access
is no longer the blocker. Starting from clean `af6aeca`, used the separately
authorized `minecraft-edu-skin-publication.i64` copy in the same `ida-tacz`
directory. Destination absence was checked before creation; source and copy were
each 3,170,679,047 bytes with SHA-256
`EE15637783FFBFD9B73C963122ECEAF9CEBB5BB15A2B2F7F525835F4B4B05975`.
Opened only task session `skin-publication-own` against that copy, image base
`0x100000000`. Closed it successfully with `save:false` after research. No existing
session, including `c2b17fcc`, was queried, saved or closed in this follow-up.

All addresses in this section are **Education 1.26.33 Mach-O research citations**,
not Windows 1.26.51 offsets, layouts or hook contracts. Function identities below
combine call-chain evidence with existing leads; RTTI explicitly names the
incoming `PersonaNetworkHandlerDelegate` callbacks. Used paginated instructions
to verify important branches; truncated decompiler output is not negative proof.

### Shared lifetime does not freeze serialized metadata

- `ClientSkinInfoData::updateSkin` candidate `0x103A2FF40` copies the input shared
  owner at `0x103A2FF60–76`, then uses that same owner for skin-image mutation at
  `0x103A30066–6D`, image processing at `0x103A30072–92`, and cape mutation at
  `0x103A3009B–9E`. Its dirty/valid writes follow those operations. Hook return
  alone therefore establishes neither immutable input nor GPU publication.
- Wrapper setter `0x109A5BF70` obtains the existing owner at `0x109A5BF87`; it
  writes arm-size at `0x109A5C085`, color at `0x109A5C08F`, then Persona data.
  The inspected function does not clone the owner or acquire a lock before these
  direct writes. Geometry/min-version setter `0x109A5BE50`, called at
  `0x10217E361`, and image setters `0x109A5C2B0` / `0x109A5C3B0` likewise mutate
  the existing owner. This establishes mutability, not actual concurrent writes;
  caller ordering must still establish any safe metadata-copy interval.
- Player update candidate `0x109A43270` shares the input owner into the player's
  wrapper at `0x109A4328A–2A6` and then reads its metadata/animation. That is useful
  provenance evidence, but does not prove exclusion of other native writers.

### Incoming completion has a real request sequence check

The incoming path must not be described as lacking a generation check:

| Stage | Concrete Education evidence | Established / limit |
| --- | --- | --- |
| Sequence origin | Delegate constructor `0x1033C1510`, `0x1033C16AD`, initializes `+0x110` to zero. Enqueue `0x1033C6280` reads/increments it at `0x1033C62EA–2F5` or `0x1033C63D9–3E4` | Both input branches take the previous 32-bit value for a new request; reset/wrap behavior is not a world/resource epoch proof |
| Request construction | RTTI string `0x10D2090CB` names `shared_ptr_emplace<SkinProcessingRequest>`; vtable address point `0x10F27F5D8`. `0x1033C63A1–3A8` / `0x1033C6483–48A` store sequence at allocation `+0x38`, request object `+0x20` (object begins at allocation `+0x18`) | Resolves the previously unknown request integer; the active Windows SDK still declares `SkinProcessingRequest` as an empty placeholder |
| Supersession | Enqueue calls UUID queue removal `0x1033C66F0` and erases the UUID from delegate `+0xD8` map via `0x10340E480` at `0x1033C62C7–2D5`; erase unlinks/frees the node at `0x10340E6CA–6E6` | Old completion cannot pass a missing or different map sequence in the inspected path; no universal cancellation claim |
| Start processing | `0x1033C524D` reads request `+0x20`; `0x1033C5267` obtains UUID map entry; `0x1033C526C` writes entry `+0x20` | Establishes request-to-current-map sequence propagation |
| Repository completion | RTTI `0x10D208D41` names `_createPersonaCompleteCallback`; operator `0x10340D740` reads request sequence at `0x10340D7B1`, matches UUID/sequence at `0x10340D894–8A0`, then calls apply at `0x10340DB32` | Weak lifetime and current-request checks precede apply |
| Apply and geometry completion | `_applyPlayerSkin` candidate `0x1033C7440` compares map sequence at `0x1033C757D`. Remote geometry closure captures sequence at `0x1033C7704–708` / `0x1033C779D–7A3`; operator `0x10340EED0` compares it at `0x10340F01D–021` before Player update `0x10340F079` | RTTI `0x10D209273` names `_applyPlayerSkin` closure. Mismatch skips assignment; this does not prove GPU/resource generation or local-player-only provenance |

The remote apply path calls `createOrUpdate` with async=true at `0x1033C780C`;
the local path uses async=false at `0x1033C7A28` and Player update at
`0x1033C7AC2`. Those branches cannot be assumed to share callback timing.
The unrelated `0x1033BDC4E` increment of another object's `+0xD8` was not used as
request-generation evidence. Weak/shared control-block operations protect
lifetime; they do not establish a metadata mutex or immutable capture.

### Geometry completion precedes separate texture publication work

`0x102183600` builds the geometry completion (vtable `0x10F16F428`, operator
`0x102193570`) with weak client, full-ID and user callback captures. The operator
compares registry full-ID at `0x10219376E–7CA`, then clears loading at
`0x1021937CC`. A missing/failed weak lock at `0x102193584–59D` jumps to
`0x10219387F`, where the optional user callback still runs at `0x10219388B`.
Thus a wrapper callback must enforce its own valid context; callback invocation
alone does not mean the registry operation succeeded. The incoming callback
above has additional request checks; the generic geometry closure does not
supply their complete lifecycle contract to every caller.

The `tick` candidate `0x10217C7B0` is called at `0x1024FF434` from an RTTI-identified
`MinecraftGame::_update()::$_5` closure. Its resource initialization helper
`0x10218EA20` binds resource definitions and writes initialized=1 / dirty=0 at
`0x10219057D–581`. These are CPU/resource initialization writes.

The `frameUpdate` candidate `0x10217B230` has one direct caller, `0x1021DFEF0`
at `0x1021E0041`, referenced by vtable slot `0x10F170EF8`. It checks native
texture state / initialized / dirty at `0x10217B533–55C`, copies CPU image at
`0x10217B59D`, builds upload data at `0x10217B5AD`, creates texture data through
`0x10B6C2F10` at `0x10217B73B`, and replaces entry `+0x60` texture references
through `0x10B6C2E10` at `0x10217B7B2`. Dirty is cleared at `0x10217C348` after
skin/animated/cape processing. Geometry completion and initialized alone are
therefore insufficient publication boundaries.

Followed creation through `0x10B6C3370` -> `0x102B35950` -> `0x102B36210` ->
`0x10B6F7490` -> `0x10B7EEF20` / `0x104A05C00`. The inspected creation path calls
`0x102B36210` at `0x102B35D5B`, then updates native counter/state via
`0x102B35E15` / `0x102B35E1D`. These atomics are not a demonstrated Windows
`TextureLoadState::LoadedBit` handoff or proof of exclusion against first-person
draw. Windows SDK `LoadedBit` is `1 << 1`; the Education test at `0x10217B54B`
uses bit 0, so the constants must not be ported by appearance.

Shutdown candidate `0x10217F7A0` calls unload at `0x10218044A` and clears
initialized at `0x10218044F`. Unload `0x103A30280` releases skin/cape/animated
texture resources and constructs a new empty serialized owner at
`0x103A302D5–2E9`. This proves withdrawal work, not that every old callback is
cancelled or belongs to a different resource epoch.

### Remaining implementation obligations and validation

1. Establish a legal access interval for the exact Windows 1.26.51 owner and
   exclude metadata writers throughout a coherent classic wide/slim snapshot.
   Native synchronous access may discharge this; guessed ThreadOwner marker
   semantics, shared ownership, TACZ locks or thread-hash equality cannot.
2. Tie a current local-player snapshot to the current registry color resource at
   a verified Windows render handoff, including native writer ordering. The
   Education request sequence does not by itself identify a GPU publication.
3. Connect request replacement, delegate lifetime, world/account transitions and
   reload/shutdown to invalidation before draw, including A -> B -> A, sequence
   reset/wrap and callbacks still invoked after geometry context failure.
4. Use real typed Windows signatures with static assertions and any required
   secondary-base adjustment only after the phase is verified. Both
   `SkinProcessingRequest` and `PersonaNetworkHandlerDelegate` are empty SDK
   placeholders; `FrameUpdateContext` must remain reference-only. No inferred
   Education layout, RVA hook or placeholder-by-value ABI is an implementation.

Updated this document, CHANGELOG and the external findings report only. Existing
read guards, defaults and draw-time borrowing remain; no native-arm experiment,
hook, snapshot or new binding claim. Builds/tests were not repeated because no
code changed; the preceding successful dual Release / 434-test / focused 5-test
results remain historical validation of the existing implementation, not proof
of this contract. Reviewed documentation diff/encoding and final client x64
Release configuration. No deployment, game start/stop, push, merge, ROADMAP edit
or interaction with hi3.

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
