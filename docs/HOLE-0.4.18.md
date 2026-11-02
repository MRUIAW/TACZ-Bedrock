# Bullet holes — 0.4.18

**2026-11-02: 0.4.18 is NOT accepted. Native UVBias is committed in `a0a2aa2`;
colour-sprite extent correction is CPU-tested but live colour attribution remains
open. Per-hole emissive/PBR work is paused.**
Task 1: `068597b0c283730898e7967a798cd89966918e57`.

## Colour-layer investigation after a0a2aa2

User reports wrong blue/red/pink/green colours in normal, deferred and RTX with
hi2's selected pack. Normal's failure cannot be explained solely by deferred
dielectric reflection. `2026-11-02.8.log` contains no `[hole-client]` draws, so it
does not establish the failing sprite/atlas dimensions or actual GPU binding.

### Evidence and bounded correction

- Selected global pack: Mr.Atlaz's **COMPLETELY NORMAL RTX 2.1.0**, UUID
  `e5639816-15f4-4606-ae98-2aaf1b9cdf4e`, `all_effects`; clear-water addon 1.5.0
  is above it. Actual `Mr(1)/textures/blocks/{quartz_block_side,planks_birch}.texture_set.json`
  maps `color` to the unsuffixed resource, `metalness_emissive_roughness` to
  `_mer`, and `normal` to `_normal`. All six inspected PNGs are **32x32**, despite
  the manifest's general 16x colour/32x normal description. Pale colour versus
  blue/purple normal images are visually distinct; resemblance is not binding proof.
- Moving renderer's `atlas.terrain` requests **Color=0** (Education constructor
  `0x10375283b–0x1037528af`, layer helper `0x10b6f5a70`; hi2 Windows constructor
  `0x14625f900–0x14625f9a4`, helper `0x144b0f120`). Particle static-resource init
  Education `0x103920100`, terrain load `0x1039202cf–0x103920332`, also requests
  layer 0. Generic particle atlas and terrain atlas are distinct.
- Vanilla destruction helper Education `0x10416f050` / Windows `0x1446d0da0`
  supplies sprite origin and **separate U/V extents** to destruction emission:
  Education `0x10416fb0c` / `0x10416fc6c`, Windows `0x1446d1b34–0x1446d1b47` /
  `0x1446d1c10–0x1446d1c2d`. The inspected emission path does not forward its PBR
  handle. Preserve its special cropped sprite, rather than reconstruct a full tile.
- Native packer Education `0x10b85e8f0` independently sizes width/height;
  `0x10b85f2e0` normalizes by `(width,height,width,height)` at
  `0x10b85f4d5–0x10b85f4f9`. This proves rectangular-atlas support, **not** that the
  failing hi2 atlas is rectangular.
- Demonstrated code defect: `hole::patch` used `(u1-u0)/16` for **both** axes.
  That can escape a rectangular colour sprite or ignore part of a taller one.
  It now divides each returned extent independently. Same random offsets, 1/16
  per axis, geometry, native UVBias, lighting, material route, lifetime and transport.
  Synthetic tests demonstrate the former escape and corrected containment for
  both atlas aspects, rectangular sources and a 14x16 crop, including native
  packed/decode containment. **This is not yet the evidenced root cause of the
  reported live colours; square sprites are unchanged.**

### Backend/PBR distinction and diagnostics

Normal SingleBlock PS `eafe6e3aeb841f8c` directly samples the material colour
texture, with no PBR-index lookup. Deferred PS `75bd0b995209e3a5` samples base
colour before the 65535 check (line 459); valid indices then map MER/normal
coordinates. SingleBlockPrepass PS `53b8330a949fc65c` similarly samples base colour
at line 226 before checking PBR at line 258. These static native/shader paths
are not a capture of the live RTX final draw. Normal VS `11432c9d87615550` applies
UVAnimation after native UVBias decode; no shader/constants change is made here.
ParticleForwardPBR exposes texture flags/MERS uniforms rather than the same
SingleBlock per-sprite PBR-index contract. Copying a block's real PBR handle is
not required merely to obtain destruction colour and would inherit block MER/
normal/emission, **not** the hole's independent cooling/emission curve.

`/taczhole diag 8` now logs (within the existing count/time bounds) native sprite
source resource, texture-set translation index, sprite/submitted PBR indices,
selected Color(0), full sprite UV bounds, texture/source dimensions, offsets,
bound atlas path/dimensions, and whether its CPU resource matches a typed native
`getTexture(..., Color)` resolution. No translation layout is fabricated and no
GPU-binding proof is inferred from that comparison. Translation contents/pack
provenance beyond the exposed resource/index are not available through the
incomplete SDK translation type.

For live confirmation, keep the selected pack, arm diagnostics before shots on
quartz and birch in **each** backend (re-arm after a backend/resource change),
compare with ordinary block-breaking particles and retain matching `source`,
`atlas` and `draw` lines/screenshots. Verify patch bounds stay in sprite bounds,
`colorResourceMatch=true`, correct atlas path/dimensions, and pale rather than
normal/MER texels. Repeat a default-pack control. If square bounds or wrong
colours persist, this extent correction does not explain the failure: capture
the actual draw's texture/mip/UVs rather than changing PBR blindly.

Verification: server Release and final client Release builds pass; full CPU
suite **417 cases / 1,244,326 assertions**, hole-only **10 / 304,870**, zero failures.
Client Release selected. CPU tests do not prove GPU sampling. No version bump,
push, deployment, game/server launch, new hooks or partial emissive implementation.
RTX birth glow and deferred exact-black cooling remain paused/unresolved.

## Live review of 5fbe001 (supersedes the original release evidence below)

User reports six faces/slabs/stairs/oblique views, block removal/same-shape
replacement, no entity holes, no regressions and rejoin clearing OK. Colours are
wrong (plain often, packed occasionally), RTX birth has no glow, and deferred
cools to grey rather than black. These are **not accepted limitations**.
The separate deferred held gun/arm dark-room lighting issue is recorded in
ROADMAP only; gun/arm code is unchanged.

Read-only `2026-11-02.7.log`, 18:55:40–18:56:15, confirms 85 deferred/packed
draws: 24 at (-81,-59,-53), 31 at (-79,-59,-53), 30 at (-21,-59,-27).
Reported patches have width 1/1024; all use PBR=65535 and birth light=15.
These are CPU-side coordinates, not GPU captures or proof of sampled colour.

### Native UV contract now established

`Tessellator::end` Education **0x10342c9f0**, Windows **0x1459cbc80**,
independently tests generation bits 1 (normals/tangents) and 2 (**UVBias**).
The former does NOT pack UVs. The latter computes the minimum U/V of each
quad and, for each coordinate, writes:

```text
q = round(clamp(uv, 0, 1) * 65535)
word = (q >> 1) | ((uv == quadMinimum) ? 0x8000 : 0)
storedFloat = word / 65535
```

Windows **0x1459cbfb1–0x1459cc1ae** confirms bit2, min comparisons, round,
`shrd ax,di,1`/`shrd cx,si,1`, and normalization. Constants read from both
executables are 65535 and 1/65535. Vanilla moving-block on-demand tessellation
Education **0x1036de040** passes UVBias at **0x1036dec9a**; Windows
**0x1460c22f0** passes it at **0x1460c2ea0**. Block face code writes ordinary
sprite UVs first (Education **0x103650280**, UV stores at **0x103650e25**).

The release's `plain` omitted this step, explaining atlas doubling/wrapping.
Its manual `packed` inverse was NOT vanilla encoding: it chose flag from the
absolute coordinate instead of quad minima and did not implement the native
inward edge bias. That is a demonstrated encoding defect, but the small
packed-mode difference alone does **not** establish every reported wrong colour.

Committed correction (`a0a2aa2`): pass ordinary UVs to `end(NormalsAndTangents | UVBias)`
in all backends, so the native encoder runs exactly once after tangent generation.
Remove the temporary UV command, state and manual inverse. The enum values and
end signature are asserted. Synthetic tests check quad flags, decoded patch
containment for the logged sprite rectangles, and dense coordinate quantization.
This correction is not live-accepted and is not claimed to solve lighting colours.

### Atlas binding versus material lighting

- Moving renderer construction Education **0x10375283b–0x1037528af** loads
  **`atlas.terrain`** into the native atlas member. Windows constructor counterpart
  **0x14625f8d4–0x14625f9a4** stores moving renderer vtable **0x14e981b40**,
  block tessellator at +0xb8, and that same atlas at +0xc0. Its render slot is
  **0x14628a500**, corresponding to Education **0x103774a50**.
- Destruction sprite helper Education **0x10416f050**, Windows
  **0x1446d0da0**, resolves custom destruction texture or weighted BlockGraphics
  texture coordinates; it does not encode UVBias. It shares the block graphics
  texture-coordinate source used for ordinary block tessellation. No evidence
  supports switching to an unrelated particle atlas or a PBR UV rectangle here.
- Normal SingleBlock fragment `eafe6e3aeb841f8c` samples `s_MatTextureTexture`
  at t0 using decoded UV0; deferred `75bd0b995209e3a5` samples the same logical
  material texture at t2. No-PBR=65535 skips PBR texture-set scale/bias lookups.
  Runtime GPU binding/mip choice for the failing frames is not captured; static
  atlas-name/source correspondence alone must not be overstated as a GPU capture.
- Deferred fragment lines 459–460, 858–865 select default roughness=1,
  **metalness=0, emissive=0** for 65535. Lines 1052–1063 compute dielectric
  F0=0.04 even when base RGB=0; later specular IBL, spatial lighting and scattering
  are not simply multiplied by the particle tint. This provides a mechanism for
  grey and position-dependent reflected colour, **not proof of each screenshot**.
  The CPU cooling/two-light-nibble calculation is not the final GPU shading law.

### Stop boundary: RTX glow and deferred black remain unresolved

Lighting UV15 is not a physical emissive material. Borrowing the struck block's
PBR handle would borrow its metalness/normal/emissive properties, not implement
the hole's light curve. The SingleBlock shader uses its PBR-data index/uniforms;
there is no emissive per-vertex input in the inspected SingleBlock signature.
Setting `mNextMERS` by name without an end-to-end binding would not prove a fix.
SDK `PBRTextureDataManager` / `PBRTextureDataDescription` / `PBRTextureData` and
`RenderParticleDescription` lack complete usable declarations for safe per-hole
registration/submission. Global actor/particle MERS setters are not per-hole
controls, and mutating them would affect unrelated draws.

No change to emission, specular lighting, fog/scattering, or normal/RTX colour
constants has been made. No shader/global-renderer patch or borrowed unrelated
block material was substituted. Further work needs a vetted native per-hole
PBR-registration interface, or approval for a dedicated unlit/emissive particle
or material route (a rendering divergence). **Do not describe this as a completed
three-part live fix; no requested fix commit is made at this boundary.**

The remaining release sections are historical where they describe the removed
temporary toggle or original build counts. New review/build details are appended
to external `hole-findings.md`.

Historical UVBias review verification: server Release build passed (30.235s), final client/test
build passed (31.657s), full CPU suite **416 cases / 1,228,964 assertions**, no
failures/skips; hole-only **9 cases / 289,508 assertions** (407 unrelated filtered).
These validate the UVBias correction, not RTX glow/deferred-black or final GPU
sampling. That correction was subsequently committed as `a0a2aa2`.

## Java contract and implementation

Citation root `J` = `_reference/TACZ/src/main/java/com/tacz/guns/`.

| Contract / reference | Implementation |
| --- | --- |
| `J/entity/EntityKineticBullet.java:478–513`: per-pellet block hit, cancellable `AmmoHitBlockEvent`, explosion short-circuit, one hole | `src-server/server/BulletSystem.cpp`, `AmmoHitBlockEvent.h`: authoritative block-hit branch, shot-time ammo/gun/display IDs; no hole on cancelled/explosive/target/entity hits |
| `J/particles/BulletHoleOption.java`: face, block position, ammo/gun/display IDs | `src/net/BulletHolePacket.h`, `src/model/BulletHole.h`: bounded versioned custom payload, additionally dimension and double hit coordinates (the vanilla particle envelope normally supplies these) |
| `J/client/particle/BulletHoleParticle.java:43–119`: width 0.1, alpha 0.9, tracer fallback, random patch and lifetime | `src/pack/HoleAssets.cpp`, `src/nbt/GunItem.*`, client `BulletHoles.cpp`: captured display tracer → default gun display → ammo tracer/default white; uniform independent offsets [0,16), independent Bedrock destruction U/V extents /16 (Java's shared U density assumes square atlas/sprite) |
| `:92–99`: model-shaper particle icon, not hit-face texture | `LevelRendererPlayer::getDestructionParticlesTexture(IRandom&, Block const&)`: vanilla Bedrock block-break/destruction particle texture, used identically for every hole face |
| `:130–177`: six direction rotations, lift 0.0005, cooling, light and fade | `src/model/BulletHole.h`: six-face geometry; `light=max(15-floor(age/2),0)`, vertex RGB=tracer×light/15 and both native sky/block light channels; alpha 0.9 fading after threshold×life |
| `:185–200`: air, empty shape, hit±0.1 missing collision bounds; no identity check | `src/native/BulletHole.h`: bounded per-retained-hole validation each client tick; same-shape replacement keeps the original patch; no global block-update hook |
| `J/config/client/RenderConfig.java:35–39`: life 400, fade threshold 0.98 | Existing-style client `config/render.json`: `bullet_hole_particle_life`, range [0,INT_MAX]; `bullet_hole_particle_fade_threshold`, range [0,1]. Default life=400+uniform[0,200) ticks |

### Impact recipients

Vanilla `ServerLevel.sendParticles` source captured in external
`stage5-vanilla-ServerLevel.java:1122–1156` constructs the ordinary packet with
force=false, checks the same level, and uses strict distance **<32** from the
player's block-position centre to the impact. Force=true's 512 is unused.
Our server iterates players by impact dimension/range, independently of shooter
distance and bullet trackers. LL custom packets provide no unmodded-client hole
visual; no vanilla particle/decal is emitted as a fallback.

### Collision and lifecycle

Approved Education `BlockType` RTTI/typeinfo/vtable are `0x10d783140`,
`0x10f642e38`, `0x10f632e90`. `getCollisionShape` body `0x10a476060` already
returns enclosing **world-space** bounds, including block-position translation;
the adapter does not translate them twice. Java checks enclosing bounds, not
individual stair cavities. Addresses here are evidence only, never hook targets.

`ClientShooter.cpp` drives real ticks and exit clears; pool scope changes clear
on dimension transfer; resource keys/gun-pack generations and a typed
`ClientInstance::$onActiveResourcePacksChanged` hook clear resource-dependent
state. The latter uses `thisFor<IClientInstance>()`. The folded
`onRequestResourceReload` thunk is deliberately not hooked. Packet inbox entries
carry world/generation stamps and pure data only; no world lookup on that thread.

## World hook and backend evidence

Fresh production hook: `LevelRendererPlayer::$renderEntityEffects`, exact
`void (LevelRendererPlayer::*)(BaseActorRenderContext&)`, with signature
assertions on both virtual and exported thunk. Original first; owning-client,
world-session and local-player guards keep it inactive at the menu. This is a
primary camera-base override; no RVA or placeholder-by-value hook is used.

Static correspondence: Education `0x10416eef0` / Windows `0x1446d0c10`, called
from camera render Education `0x10413d540` / Windows `0x144686e50`. The user
accepted the settled first-person probe as once per rendered frame/view in
normal, deferred and RTX, same frame as the first-person hook, no duplicates or
errors. Read-only aggregation of supplied `2026-11-02.5.log` found 282 settled
RTX, 77 deferred and 6 normal reports with min=max=1; four earlier RTX loading
reports contained zero-call frames. This does not assert callbacks during loading
or validation of arbitrary additional camera views.

Initial probe `059ac6d` (separately reverted as `6946d2e`) showed ordinary
moving-block/entity blend smooth on normal/RTX but deferred cut at alpha≈0.5.
Shader research explained why: generic `MeshFallbackForwardPBR` fragment
`433763978675c755` unconditionally discards alpha<0.5; SingleBlock fragment
`75bd0b995209e3a5` has no discard. The moving-block flag selects SingleBlock:
Education translator `0x10b5cdda0` / Windows `0x148d3abb0`.

Probe **`8adce8f` THIRD quad** supplied the complete SingleBlock inputs and
scoped `isDrawingMovingBlock=true`, `isAlphaMaskedTintEnabled=false`. The user
confirmed smooth alpha 0–1 in **all three backends**, no `singleblock incomplete`.
It was separately reverted as **`ff7fa08`**. The production hook is new, not
retained probe machinery.

All production backends use native moving-block `RenderlayerBlend` with those
exception-safe scoped flags, native `NormalsAndTangents`, cooling lighting UV1
and no-PBR ushort 65535. Local hit-relative geometry preserves small offsets
under native position packing. The atlas/material are borrowed from the native
moving-block renderer during submission, not owned or patched. No cutout,
entity-material fallback, shader modification or backend omission is used.
Expected result is true translucent alpha/fade everywhere; production acceptance
and UV correctness remain the visible checklist below.

## Temporary live UV choice — remove after user selection

**`/taczhole uv plain|packed` is temporary and memory-only.** Default **packed**
is logged at enable; mode changes are logged and invalidate existing meshes,
not their random patch, age, lifetime or tint. The choice is never written to
config and resets to packed on mod enable. It is safe to select at the menu.
After the user's live choice, remove the command/state and retain only the
chosen encoding in a follow-up change; do not claim this A/B tool is permanent.

- `plain`: ordinary atlas coordinates, identical to the original partial draw.
- `packed`: inverse of SingleBlock VS `686c957338d28977`, lines 271–296:

  ```text
  word = round(input * 65535)
  uv = ((word << 1) & 65534)/65535 + bit15/16384 - 1/32768
  low15 = round((intendedUV + 1/32768 - flag/16384) * 65535/2)
  ```

  The flag is zero except beyond flag0's upper representable coordinate, where
  flag1 reaches the atlas endpoint. The word is submitted inside its native
  ceil(float×65535) upload bin to avoid float edge round-up. Arbitrary floating
  coordinates cannot be represented exactly: shader-decoded error is bounded
  by 1/65535 (tested). Every flag0 code and a dense atlas-coordinate sweep are
  checked through the native uploader's CPU packing model.

**Why packed by default:** the inspected generic mesh packer (Education
`0x10b6e91a0`) writes ordinary UNORM16 coordinates while SingleBlock decodes the
special word above. Ordinary 0.25 becomes approximately 0.5. Vanilla moving-block
rendering does select this family and native block tessellation has its own UV
preparation, but the complete vanilla UV encoding/conversion chain was not
established end-to-end; this is supporting evidence, not a live result.
The previous white/endpoint alpha ramp alone cannot settle atlas sampling.

### Particle sprite source

The typed SDK helper `LevelRendererPlayer::getDestructionParticlesTexture`
returns the atlas `TextureUVCoordinateSet` for vanilla block-destruction
particles, using an `IRandom&` and the block state, **no face argument**. The
client passes its level's native random and current struck block once per hole
preparation, then caches the chosen UV patch. This replaces the earlier
`BlockTessellator::_getMappedTexture(block, hitFace)` adapter. No namespace,
gun-pack, block-name or dedicated decal texture branch is added. A typed static
signature assertion guards the helper; client build/link resolves the symbol.

## Cap and approved differences

- **16,384 retained holes; oldest first** (`pop_front`, append new at back).
  Inbox is independently bounded at 16,384, also dropping oldest. Java
  `ParticleEngine.tick()` drains pending FIFO into
  `EvictingQueue.create(16384)` per render layer; Guava `EvictingQueue.add()`
  removes the head when full, then appends. Verified sources:
  [ParticleEngine](https://github.com/mahtomedi/minecraft/blob/main/src/main/java/net/minecraft/client/particle/ParticleEngine.java),
  [Guava v32.1.2 EvictingQueue](https://github.com/google/guava/blob/v32.1.2/guava/src/com/google/common/collect/EvictingQueue.java).
  Java's terrain-layer cap is shared with other terrain particles; this mod's
  separately rendered holes have the approved equivalent numeric cap.
- **Approved minor defensive difference:** int64 lifetime addition avoids Java
  int overflow at extreme permitted config values.
- **Approved minor defensive difference:** threshold=1 retains finite alpha 0.9
  until expiry instead of submitting Java's 0/0 NaN alpha.
- Bedrock's native destruction sprite/collision-bounds adapters and custom
  transport implement the engine-equivalent contract, not Java model assets or
  vanilla particle packets. Temporary UV selection explicitly awaits live choice.

## Diagnostics, tests and release

`/taczhole diag <n>`: 0 stops; 1–64 arms a 20-second window, client and server;
C2S rearming is throttled to one second. Server logs impact/face/recipient count
and exclusions; client logs received block/face/random offsets/life/tint,
prepared patch/backend/UV mode and eventual removal reason. No default per-hole
diagnostic logging. The server budget is global and bounded; client tags at most
the armed count. A zero stop/rearm clears existing client diagnostic tags.

Synthetic `tests/BulletHoleTests.cpp` covers range/dimension, bounded payload,
six faces/lift/winding, patch range, cooling/light/fade/lifetime endpoints,
removal/exclusions, lifecycle/cap/FIFO, exception-safe flags, in-memory tracer
assets, and packed UV inverse/native upload. No loaded gun pack or installed
world is a hole-test dependency. CPU tests do not execute Minecraft rendering.

Release sync includes `xmake.lua`, `tooth.json`, both pack manifests,
`tests/ItemTooltipTests.cpp`, CHANGELOG and ROADMAP. Server/client Release and
tests passed, with client Release left active. Full suite: **416 cases /
1,159,330 assertions**, zero failures/skips. Hole-only filter: **9 cases /
219,874 assertions**, zero failures (407 unrelated cases filtered out). Fresh
server Release build succeeded in 32.109s; final client/test build in 36.172s.
Compiler warnings include existing hook-macro unused counters and the existing
`GunHud.cpp` flying-item function-pointer cast; no build errors.
No push, deployment or launch is part of this task. Current
0.4.17 RTX muzzle cutout is unchanged; trying this world-pass route for muzzle
flash remains a later roadmap item.

Research log: append-only external `hole-findings.md`; approved `ida-tacz`
database/Mach-O and cached shader/Windows cross-check listings only. No original
Education database, `ida-edu*`, hi3 or unrelated process is used.

## Live acceptance checklist (not run)

1. [ ] **UV first:** create holes on recognizably textured blocks; alternate
   `/taczhole uv plain` and `/taczhole uv packed` on the SAME holes, in normal,
   deferred and RTX. Compare to vanilla block-break particle texture, including
   blocks whose faces differ. Record the correct mode per backend; then remove
   the temporary toggle and keep only the accepted encoding.
2. [ ] All six faces; slabs/stairs; close oblique views, width/lift/no z-fighting.
3. [ ] Air/empty shape/bounds change removes; same-shape replacement retains.
4. [ ] Two players: viewer near impact but far from shooter receives, outside
   strict 32-block impact range does not; dimensions/unmodded clients isolated.
5. [ ] Rejoin/dimension/resource reload clears; bounded cap and diagnostics.
6. [ ] True alpha 0.9 and smooth late fade in normal/deferred/RTX; cooling to black.
7. [ ] No explosive/cancelled/target/entity holes; no shot/hit/sound/shell/flash regression.
