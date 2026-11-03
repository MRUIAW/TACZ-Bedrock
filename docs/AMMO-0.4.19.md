# Ammo entity models and flight particles - 0.4.19

Status: **implemented; live acceptance pending**.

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
blocks/second is required. Configured Java lifetime ticks become 50,000,000 ns per
tick; native default lifetime is 1,000,000,000 ns.

The vanilla per-emitter caps are intentionally retained:

- tall campfire smoke: 200;
- basic smoke: 50;
- mycelium dust: 50.

When a native cap rejects a request, no particle is spawned. The implementation
does not mutate `setMaxNumParticles`, does not hook or override
`getNumberOfManualParticlesAllowed`, and does not add reset or manual-emission
hooks. This is an accepted divergence from Java's full configured count and
oldest-first eviction; the RPG trail is about one fifth of Java's length in the
common capped case. Restoring Java's full count is future roadmap work.

The separate explicit reservation limit is 10,000 TACZ live reservations, shared
across bullets. It is bookkeeping only and retains no native particle or emitter
pointer. Per-bullet reservation is `max(1,count) * max(1,lifetime)`; rejected
native appends do not consume it.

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

The evidence is static material/shader evidence from the installed hi2 assets; the
checklist below still requires live confirmation in daylight, night and an enclosed
dark room for all three backends.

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

## Live acceptance checklist

- [ ] RPG rocket and 40mm grenade models follow up/down/side shots with correct
  orientation; AK47 without an entity declaration shows no model.
- [ ] Normal/deferred/RTX preserve translucency and back-face culling, force block
  light 15 and sample sky at the bullet in daylight, night and a dark room.
- [ ] Smoke trails use the configured count, velocity and lifetime; positive-count
  candidates within or exactly three blocks of the shooter are absent.
- [ ] Count zero emits one particle at the bullet even within three blocks.
- [ ] Models disappear on hit/removal/expiry and never outlive native residency or
  extend native draw range.
- [ ] Every native bullet tracker receives visual metadata; rejoin, dimension and
  resource/backend changes leave no stale model, particle state or resources.
- [ ] No shot/hit/sound/shell/flash/hole regression; main menu remains safe.
