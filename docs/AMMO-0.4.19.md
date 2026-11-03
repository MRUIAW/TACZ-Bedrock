# Ammo entity models and flight particles - 0.4.19

Status: **models and gameplay checks passed by user; RPG radius-32 rejection confirmed; two AWP shots diagnosed as actor-not-ready at age 0 followed by distance rejection, fix pending**.

This release adds generic ammo entity models, Java-compatible flight particles,
and an explicit JSON v1 visual companion beside the unchanged 91-byte bullet
drive payload. It preserves the accepted 0.4.15 motion, interpolation, correction,
range and native residency behavior. No game/server launch, deployment or push is
part of this work.

## Java contract

`client/renderer/entity/EntityBulletRenderer.java:46-73` resolves the gun display,
then the ammo `entity.model` and `entity.texture`. The model is independent of the
tracer flag and requires both assets. The existing loader accepts the legacy and
new Bedrock geometry formats used by `ClientAmmoIndex.java:185-221`; missing or
unsupported assets skip the model with one diagnostic.

The Java pose is the GROUND path:

`Ry(lerpYaw - 180) * Rx(lerpPitch) * T(0, 1.5, 0) * S(-1, -1, 1)`.

The client derives the rotation from the driven bullet velocity using
`atan2(vx,vz)` and `atan2(vy,horizontalLength)`, initializes old rotation on
launch, and retains Java wrapping/smoothing. The model position is the resident
native `tacz:bullet` actor's interpolated position. Drawing additionally requires
the actor's unique/runtime identity and `mActorRenderQueue` membership, so visual
metadata never extends native range or residency.

Java calls the particle spawner before the motion update. The server therefore
sends companion metadata before each authoritative physics step. The two Java
branches are preserved:

- `count == 0`: one particle at the bullet position, velocity `speed * delta`,
  configured lifetime, and no owner exclusion.
- `count > 0`: uniform path fraction plus independent Gaussian position offsets
  scaled by `delta`, independent Gaussian velocity scaled by `speed`, and strict
  squared owner distance `> 9`. Exactly three blocks is excluded.

Gun display particle overrides ammo particle. If the selected gun particle is
invalid or unsupported, it does not fall back to the ammo particle. The accepted
mapping table is:

| Java name | Bedrock identifier |
| --- | --- |
| `smoke` | `minecraft:basic_smoke_particle` |
| `mycelium` | `minecraft:mycelium_dust_particle` |
| `campfire_signal_smoke` | `minecraft:campfire_tall_smoke_particle` |

Unknown names skip emission and produce one diagnostic. No pack, gun or namespace
special case is used.

## Native particle boundary and divergence

Only the typed
`ParticleSystem::ParticleEmitterActual::_emitNewParticle(ParticleEffect const&,
Vec3 const&, Vec3 const&, float, float)` hook is installed, with an exact member
signature assertion. Native origin is called first and unchanged. The request is
thread-local and synchronous; the hook marks it busy before origin, so nested
initializer calls cannot inherit the request. Windows evidence shows the outer
initializer appends one `CommonParticle` before component/event callbacks at
`ammo-emit-body-win.txt:0x14215a590-0x14215a9b9`. The hook adjusts only the first
new vector entry, never a retained native pointer; recursive vanilla entries are
later and are untouched.

The Windows emitter tick accumulates nanoseconds at
`ammo-review-emitter-tick-win.txt:0x142158ad4-0x142158aee`, then divides by `1e9`
at `0x14215927f-0x142159288` before passing seconds to dynamic motion. Java bullet
velocity is blocks/tick, so the hook's `velocity * 20` conversion to Bedrock
blocks/second is required. The dynamic component's own Windows runtime method
`0x1461c9ce0` divides nanoseconds by `1e9` at `0x1461c9e01` and integrates
`position += velocity * seconds` at `0x1461c9f0b-0x1461c9f33`
(`ammo-live-motion-runtime-win.txt`). Configured Java lifetime ticks become 50,000,000 ns per
tick; native default lifetime is 1,000,000,000 ns.

The vanilla per-emitter caps are intentionally retained:

- tall campfire smoke: 200;
- basic smoke: 50;
- mycelium dust: 50.

When a native cap rejects a request, no particle is spawned. The implementation
does not mutate `setMaxNumParticles`, does not hook or override
`getNumberOfManualParticlesAllowed`, and does not add reset or manual-emission
hooks. This is an accepted divergence from Java's full configured count and
oldest-first eviction. The accepted estimate of about one fifth of Java's trail
refers to available particle count, not a guaranteed spatial length. The native
emitter is shared across calls/bullets and vanilla smoke of the same type, so
earlier live particles can leave fewer than 200 slots for a new shot. Restoring
Java's full count is future roadmap work.

The separate explicit reservation limit is 10,000 TACZ live reservations, shared
across bullets. It is bookkeeping only and retains no native particle or emitter
pointer. Per-bullet reservation is `max(1,count) * max(1,lifetime)`; rejected
native appends do not consume it.

## RPG smoke investigation — November 3, 2026

The user's hi2 log records serial 12 appending 10, 10 and 9 particles at ages
1–3, then zero at ages 4–9. Serial 13 appends 10 at each of ages 1 and 2 four
seconds later. These records prove append rejection, not its native stage or
the rendered lifetime of accepted smoke. The former single `rejected` counter
combined reservation rejection with every native failure to append.

Read-only checks against the approved Windows hi2 image and installed archive:

| Check | Evidence and limit |
| --- | --- |
| Mapping | Enum 69 (`CampfireSmokeTall`) maps to `minecraft:campfire_tall_smoke_particle` at `0x1421251f4-0x14212522a`. Both dispatch tables route it to the cached manual emitter. |
| Actual allowance | Installed `particles.brarchive` tall record at `0xa365`, 573 bytes, contains manual allowance 200 and native lifetime 9 seconds. Manual allowance method `0x1462a4d10` evaluates it and clamps to 2000; no separate 29-particle allowance was found. |
| Shared emitter/recreation | `0x14212c9d4` uses the per-type cached handle; it creates an emitter only when the handle is invalid, then emits synchronously through `0x142130ff0` / `0x142160c20`. Repeated requests do not create a fresh 200-slot emitter. Prior occupancy was not logged. |
| Distance rejection | `Level::addParticle`, `0x14117dec0`, checks camera distance before emitter dispatch. Radius is `32 + (clamp(8 * viewChunks,40,64)-32) * particleViewDistance`; `isGlobal=true` multiplies it by five. The production call remains `false`. Actual camera and settings were not recorded for serial 12. |
| Append target | Initializer `0x14215a440` checks stored maximum, appends zero or one 216-byte particle before component/event callbacks, then returns. The existing busy scope excludes nested initializer callbacks; only the first new entry is adjusted. Isolation of same-effect recursion before initializer entry is not established. |
| Lifetime/visibility | The hook writes 100 ticks as 5,000,000,000 ns after native initialization. Tick `0x1421594b2-0x142159541` saves lifetime, advances age, and compares the previous age against it; component expiration can also remove particles. The tall definition contains collision enabled after age one second. Append success alone does not prove five seconds of visible smoke or exclude renderer culling/collision. |

The distance gate is a candidate cause, not a demonstrated explanation for the
29-append cutoff. At approximately 7.78 blocks/tick the age-three segment ends
near 31.1 blocks from launch; the usual minimum radius is 32. Camera offset,
actual settings, corrections and earlier emitter occupancy are missing. Changing
`isGlobal` would alter particle visibility distance and cannot yet be called a
complete fix within the accepted range policy.

The follow-up adds opt-in diagnostics only, retaining the existing emission call
and sole initializer hook. Each existing bounded tick line now separates:

- `reservation`: explicit TACZ budget prevented the call;
- `distance`: no matching initializer entry and the read-only native camera probe
  was outside the mirrored radius;
- `upstream`: no matching initializer entry despite passing the distance probe
  (or the camera probe was unavailable); manual allowance, disabled/expired effect
  and invalid handle remain combined here;
- `initializer`: matching initializer ran but appended nothing.

The line also includes radius/distance squared, bullet speed, and a scalar sample
of initializer live count before/after, stored maximum, assigned lifetime and
position error. It never retains an emitter or particle pointer. Sample fields
are valid only with `sample=true`; rejected initializer samples have no assigned
lifetime. Sampling observes the initializer only; it cannot directly read the
occupancy of a manual request rejected before that boundary.

Next live check: arm `/taczammo diag 2`, wait at least ten seconds for earlier
vanilla smoke to expire, then fire one long unobstructed shot and one repeat.
Record visible lifetime as well as the diagnostic lines. No live retest was run
by the agent. If distance rejection is established, deciding whether to use the
fivefold native global radius is still required; lifting shared caps remains
deferred under the accepted policy.

## Generic fast-projectile diagnostics — 0.4.20 follow-up

The later user RPG test established distance rejection with radius 32 while the
shared tall-smoke maximum remained 200 and observed live occupancy was only about
20. This supersedes the earlier uncertainty about that live sample's rejection
stage; it does not establish any AWP cause or solve visible lifetime/range.

The reported AWP .338 configuration is mycelium, count 25/tick, lifetime 50 ticks,
delta zero and particle speed zero, with bullet speed around 55–60 blocks/tick.
At diagnostic implementation time, a missed first emission opportunity and the
32-block camera gate were hypotheses. The two-shot live result below now confirms
that sequence for those shots.
No AWP/namespace branch, new hook, `isGlobal` change, cap change, physics change,
extra random draw or retry/backfill is introduced by this diagnostic follow-up.

The existing client `/taczammo diag <count>` now samples both the driver and visual
companion inboxes. A shot is selected on its first observed packet from either
stream. Scalar records match serial, runtime and unique identity; existing serials
can therefore be compared with optional `/taczbullet diag` output. Packet observers
do not resolve actors or access native level services. Actor observations occur
in the existing tick paths, so `actor-observed` is the first sampled tick lookup
that found the matching native actor, **not** the instant its spawn packet arrived.
Already established visual states are skipped on rearm; a previously unobserved
late-tracked shot can still be selected when its metadata first arrives.

Records include:

- `ammo-client-arrival`: `driver-inbox`, `metadata-inbox`, and `metadata-applied`,
  with local ammo tick and server metadata age. Inbox tick is the latest completed
  begin-tick counter, not a network latency measurement; line order also matters.
- First `metadata-missing` driver callback, first `actor-missing` tick, first
  `actor-observed`, and `first-eligible` with source (`driver`/`fallback`), age,
  metadata age, speed and segment position. Eligible means actor + visual state +
  an age not already consumed; the line separately states particle presence and
  support. It does not assert that an append or visible rendering succeeded.
- Resolved generic particle configuration, including declared/resolved status,
  selected particle, count, lifetime, delta and particle speed.
- At most 64 particle tick lines per shot, starting at the first observed emission
  even if its age is already 64 or greater. Each line accounts for all configured
  candidates: `candidates = ownerExcluded + particles + rejected`, and
  `rejected = reservation + distance + upstream + initializer`. Budget rejection
  occurs before candidate generation, as before; those slots consume no RNG.
  Count zero still creates one candidate and bypasses owner exclusion.
- Existing radius, attempted candidate camera-distance squared range, initializer
  live-before/after, stored maximum, assigned lifetime and append position error.
  `initializerFull` is a subset of `initializer`: an observed failed initializer
  with live-before >= stored maximum. `reservationsLive` is TACZ bookkeeping,
  **not** native occupancy. `sample=false` means native live/max are unavailable.
  `upstream` cannot separate manual/shared-cap denial from disabled/expired effects
  or invalid handles; no matching initializer entry means occupancy is unobserved.
- One `ammo-client-summary` per selected shot at server removal, visual expiry,
  window end, rearm, stop or lifecycle clear. It retains first ages/ticks, missing
  metadata/actor callback counts, duplicate-age skips and emitted log-line count.
  Unseen stages remain age -1. Summary counters stop at the first finish boundary.

The arm window ends at 20 wall-clock seconds or 400 local ammo ticks, whichever
comes first. At most 16 identities and 64 particle lines per identity are retained;
arrival/gate/config/pose records are once per stage, with no per-candidate logging.
`0` stops active samples; rearming/stop retains the existing one-second cooldown.
World exit, dimension or pack changes clear samples. Diagnostics never retain a
native actor, emitter or particle pointer. The ordinary unknown-asset diagnostics
remain independent of this opt-in budget.

### User sampling procedure after main-session review/deployment

1. Keep the camera and particle settings fixed, record perspective/backend,
   particle/view distance, gun/ammo, and whether the shot hits or expires. Wait at
   least ten seconds after previous particles before the first shot.
2. In the **client** command input run `/taczammo diag 2`, then within 20 seconds
   fire one AWP shot along a clear unobstructed line. Fire one repeat at least ten
   seconds later but before the arm window ends. Each pellet consumes one slot.
   If the repeat cannot fit, use `/taczammo diag 1` for each isolated shot instead.
3. Wait for removal/summary or the 20-second window, then run `/taczammo diag 0`
   (at least one second after the last arm). Save all `[ammo-client` log lines from
   the control line through summaries. Include observed trail start/end and visible
   lifetime; an accepted append alone does not prove visibility or lifetime.
4. Compare each serial's arrival order and first eligible age/segment, then candidate
   counts, owner exclusion, camera probe and rejection stages. Radius 32 with
   outside candidates and no initializer supports distance rejection for those
   requests. A late eligible age alone does not establish why the actor/metadata
   arrived late. Never label `upstream` as a proven cap failure.
5. If additional movement evidence is needed, first run `/taczbullet diag 2`, then
   `/taczammo diag 2`, and repeat the same two shots; correlate serials. Afterwards
   run `/taczbullet diag 0` and `/taczammo diag 0`. The extra bullet diagnostic has
   its own substantially larger 400-tick-per-pellet log budget and is optional.

Synthetic fixtures cover either metadata/driver arrival order, identity mismatch,
zero/16-shot limits, exact window expiry, finished identity retention, 64-line
limits, owner boundaries and count-zero behavior. Deterministic 55/60-block segments
illustrate how a late segment can fall outside radius 32; they are mathematical
fixtures, not evidence that this occurred in an AWP game session.

Validation in the isolated `awp-diag-0420` worktree based on `34907cf`:

```powershell
xmake f -y -p windows -a x64 -m release --target_type=server
xmake build -y tacz
xmake f -y -p windows -a x64 -m release --target_type=client
xmake build -y tacz
xmake build -y tacz-tests
xmake run tacz-tests
```

Server Release passed (40.469 s); client Release passed (48.719 s), and the final
client-only diagnostic refinement rebuilt successfully (21.375 s). Test build
passed (25.219 s); full run passed **436 cases / 1,244,799 assertions**, zero failed
or skipped. The pre-existing test suite's reference assets were copied read-only
from the main checkout's `_reference/TACZ/src/main/resources` into the ignored
worktree reference directory; the new diagnostic tests use only synthetic data.
Expected negative Lua fixtures printed exceptions while their assertions passed.
Build warnings include existing hook-macro unused counters, filesystem `u8path`
deprecations and the existing GunHud function-pointer cast; no build error.

`git diff --check` passed. Static comparison with `34907cf` confirmed unchanged
native emission call/range flag, sole initializer hook, RNG expressions,
velocity/lifetime writes and reservation checks/adds. Final xmake configuration is
Windows x64 Release, `target_type=client`; version remains 0.4.20. The client DLL
at `bin/tacz/tacz.dll` has SHA-256
`AFD3604DC455F9B64A489A5D4EF04264BA66F8625F66574577336F5391CCED2B`.
No deployment, game start/stop, push or dev merge was performed by the diagnostic
implementation session. Its builds/tests preceded the user live sampling below.

### AWP live result — November 4, 2026, diagnosed; behavior fix pending

Evidence provenance: the user tested hi2 and the main session read `latest.log`;
the following records were supplied to this documentation session. Times are the
log's timestamps on **2026-11-04**, without a separately established timezone.
This session did not reopen the game log or run another game test.

| Observation | Serial 39, 01:28:56 | Serial 40, 01:29:06 |
| --- | --- | --- |
| Driver inbox | tick 5765, age 0 | tick 5947, age 0 |
| Visual metadata inbox | tick 5765, age 0 | tick 5947, age 0 |
| Metadata applied; actor missing | tick 5766, age 0 | tick 5948, age 0 |
| First actor observed / first eligible | tick 5767, age 1 | tick 5949, age 1 |
| First eligible speed, blocks/tick | 57.6291 | 58.4066 |
| First attempted segment minimum camera distance squared | 3541.9587 | 3535.2805 |
| First attempted segment minimum camera distance | approximately 59.5 blocks | approximately 59.5 blocks |

Both shots' first eligible tick records have `candidates=25`, `ownerExcluded=0`,
`particles=0`, `rejected=25`, `distance=25`, `radius=32`. Reservation, upstream,
initializer and initializerFull are all zero. Every recorded age from **1 through
4** has the same 25 distance rejections and zero appends. Each summary records
`callbacks=6 missingMetadata=0 missingActor=2 duplicateAge=0 lines=4`, ending with
`reason=server-remove`. Missing-actor counts are callback observations, not a
measurement of two distinct missing ticks or packet latency.

For these two shots, metadata did not prevent the age-0 visual opportunity: both
streams reached the inbox at age 0 and metadata was applied at age 0. The matching
native actor was not ready at that opportunity, while the scalar driver advanced.
When actor-backed emission became eligible at age 1, even the nearest sampled
candidate was already about 59.5 blocks from the camera, outside radius 32; all
recorded candidates were rejected before initializer entry. This establishes the
observed sequence **actor not ready -> missed age-0 segment -> eligible segments
outside the distance gate** for serials 39/40. It does not identify the native
replication/scheduling reason for actor readiness or establish its frequency.

There is **no capacity-rejection evidence** in this sample. `sample=false` means
the initializer was never sampled; `maximum=0` is an unfilled diagnostic field,
not a zero native cap. Both sampled shots appended zero particles. They do not
demonstrate the separately reported possibility of an occasional short trail, nor
show what age-0 candidates would actually have appended or rendered.

### Repair candidates to investigate, without changing current behavior

Local reference comparison uses `_reference/TACZ/src/main/java/com/tacz/guns/`
(`J/` below). `J/entity/EntityKineticBullet.java:243-285` calls the particle spawner
inside the client entity's tick before position integration and velocity updates.
`J/client/particle/AmmoParticleSpawner.java:39-84` samples the current position plus
a uniform fraction of current velocity, applies positive-count owner exclusion,
then uses `ParticleEngine.createParticle` and assigns lifetime. These methods do
not implement a queue that replays an earlier missed segment; Java's call site
already has the ticking entity. The inspected spawner directly calls its particle
engine; that is not evidence that a Bedrock emitter creation API bypasses Bedrock's
distance or rendering checks.

Current `src-client/client/BulletExperiment.cpp` resolves the native identity at
each driver tick and calls `ammo::beforeDrive` before motion integration.
`src/gun/BulletExperiment.h`, `State::tick`, still advances scalar motion when
that lookup returns null. `AmmoEffects.cpp`, `step`/`particles`, requires an actor
for emission and suppresses duplicate ages; it does not replay missing ages.
Drawing additionally checks resident identity, removal and native render-queue
membership. The native residency/range constraint remains binding for any proposal.

| Candidate for investigation only | Semantic impact and evidence required before proposing implementation |
| --- | --- |
| Preserve a bounded first-segment snapshot, then emit it only after the same native actor becomes resident | Could recover near-launch candidates without emitting while actor is missing, but this is delayed replay absent from the inspected Java methods. Specify exactly one segment/age, bounded expiry, identity/world/dimension/pack checks and cancellation on removal or lost residency; discard if never resident. Decide whether lifetime begins at replay or is aged by the delay, whether owner/camera checks use historical or current state, and how RNG draws, reservation accounting and native occupancy differ. The later camera distance check can still reject the saved segment. Replaying after a correction or hit needs explicit rules; never reconstruct a launch segment from current velocity alone. |
| Start the visual timeline only once the actor is ready | Using the current driver position preserves the existing age-1 distance failure and recovers no first segment. Restarting visual position/age at launch while physics continues introduces a delayed trail behind the driven actor and diverges from Java's same-tick position/particle relationship; define model/particle separation, lifetime and removal synchronization. Waiting to start the driver itself changes accepted physics/correction/interpolation timing and is outside this documentation task. |
| A supported custom emitter or particle definition | First establish where the creation/manual-emission route checks camera distance: a custom identifier still routed through `Level::addParticle(..., false)` can encounter the same upstream gate. Inspect supported API ownership/thread/lifecycle requirements, native emission and renderer culling, and measure configured range independently of capacity/lifetime. Establish whether a definition can express the intended distance policy without new hooks, undocumented entry points or `isGlobal` changes; feasibility remains unproven. Even a proven emitter-distance solution would not itself recover the missed age-0 segment. |

Recommendation: evaluate a bounded saved-first-segment design against Java timing
and the native residency policy first, with explicit user review of delayed replay
semantics; keep emitter/range feasibility as a separate investigation. Synthetic
evaluation should cover metadata-first/driver-first ordering, actor ready at ages
0/1/later/never, corrections, removal before readiness, world/dimension/pack changes,
zero/positive count, owner boundary, camera movement, caps and duplicate suppression.
Any later live trial must distinguish zero appends from short visible trails and
retain per-shot arrival/rejection evidence. These are proposals only: no guard
bypass, buffering, timing, emission, range flag or capacity behavior is changed here.

This documentation follow-up fast-forwarded the clean `awp-diag-0420` worktree to
`dev` at `1e17c24`. Only this topic, CHANGELOG and the dedicated AWP roadmap row
were edited. `git diff --check` and the documentation-only file scope were checked;
no build, deployment, game operation or push was needed or performed.

## Rendering and lighting

The existing typed `LevelRendererPlayer::$renderEntityEffects` hook in
`src-client/client/render/BulletHoles.cpp` remains the single world-effects hook.
Native origin runs first. Ammo drawing is gated by world/client ownership, matching
resident actor identity, actor not removed, and `mActorRenderQueue` membership.
Resource state clears on world exit, dimension change and active resource-pack
change. Removal and local expiry remove visual state immediately.

Java lighting forces block light 15 and samples sky at the bullet light-probe
position. The code packs `(15 << 4) | sky` into the native UV1 format and calls
typed `ActorShaderManager::setupShaderParameters` with the sampled `BrightnessPair`.
The route is:

| Backend | Material/culling/light evidence |
| --- | --- |
| Normal | Vanilla `entity_alphablend:entity` adds `Blending` and does not add `DisableCulling`. Its Lit=On shader `SingleBlock-11432c9d87615550.ll` consumes `TileLightColor` at byte 448. The typed setup receives block 15 and positional sky. |
| Deferred | `moving_block_blend:moving_block` adds `Blending`; base `moving_block` has no `DisableCulling`. The ForwardPBR vertex shader decodes packed UV1 and the fragment shader consumes `BlockLightColor` and `TileLightIntensity`. |
| RTX | Uses the same moving-block blend/cull state and native shader parameter setup as the established translucent world pass. |

The route has static material/shader evidence from the installed hi2 assets. The
user subsequently reported successful model orientation, all three backends,
removal, rejoin and gameplay regression checks on hi2/BDS. That report is retained
separately from the unresolved smoke count/visibility/lifetime checks.

## Companion protocol and lifecycle

The unchanged driver payload remains version 1 and 91 bytes. JSON companion v1
carries serial, runtime ID, unique ID, owner, dimension, age, life, removal state,
ammo ID, gun/display IDs and velocity. The server sends creation and every tick to
all same-dimension players, including late trackers, and sends a removed message
before native actor removal. Clients reject unsupported versions and require the
matching resident native identity before drawing.

Client processing is split into begin and end phases. Begin applies inbox updates,
scope changes and reservation retirement. The bullet driver calls `beforeDrive`
while stepping each bullet. End performs only the undriven fallback, so fallback
cannot run before the driven callback and suppress its age update. Accepted bullet
physics is unchanged.

## Files and tests

Implementation is in `src/model/AmmoVisual.h`, `src/net/AmmoVisualPacket.h`,
`src/pack/AmmoVisualAssets.*`, `src-client/client/render/AmmoEffects.*`,
`src-client/client/BulletExperiment.cpp`, `src-client/client/render/BulletHoles.cpp`,
and `src-server/server/BulletSystem.cpp`. Synthetic tests are in
`tests/AmmoVisualTests.cpp`; release metadata is synchronized in `xmake.lua`,
`tooth.json`, both pack manifests and `tests/ItemTooltipTests.cpp`.

Diagnostic follow-up validation: sequential server and client x64 Release builds
passed, followed by 429 synthetic cases / 1,244,452 assertions, zero failures or
skips. Client Release remains active. These checks validate compilation and pure
diagnostic logic; they do not establish the live rejection stage or smoke lifetime.

## Live acceptance checklist

- [x] User reported model orientation checks passed.
- [x] User reported normal/deferred/RTX model checks passed.
- [ ] Individually record any unreported model/light cases: RPG and 40mm up/down/side
  shots, AK47 without a model, culling, daylight/night/dark-room lighting.
- [ ] Smoke trails follow the accepted cap policy and configured velocity/lifetime; positive-count
  candidates within or exactly three blocks of the shooter are absent.
- [ ] Count zero emits one particle at the bullet even within three blocks.
- [x] User reported model removal checks passed.
- [ ] Individually record hit/expiry and native residency/range boundary cases.
- [x] User reported rejoin passed.
- [ ] Every native bullet tracker receives visual metadata; dimension and
  resource/backend changes leave no stale model, particle state or resources.
- [x] User reported gameplay regression checks passed.
- [ ] Main menu, count-zero fixture, full lifetime and remaining unreported lifecycle checks.
