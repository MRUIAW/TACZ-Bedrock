# 0.4.17 — local first-person muzzle flash

Initial implementation failed live acceptance; the material-group fix is user-accepted on normal/deferred,
but **both isolated entity layers show black transparent texels under RTX** (`c1b1c48` live result).
The RTX-only block-material experiment below defaults to `blend`; its final choice awaits the user's eye test.
The underlying native alpha/compositing cause remains unproven. No new hook,
game launch, deployment or push. Third-person and remote flashes remain Stages 7/8. Suppressor attachment
handling remains Stage 7 by user decision.

`J/` = `_reference/TACZ/src/main/java/com/tacz/guns/`.
`A/` = `_reference/TACZ/src/main/resources/assets/tacz/custom/tacz_default_gun/`.

## Java facts and boundary decision

- `J/client/event/FirstPersonRenderGunEvent.java:90–109`: only the local shooter's
  CLIENT `GunFireEvent` calls `MuzzleFlashRender.onShoot`. There is no pellet or shell
  request trigger. Our successful local shot site and each already-scheduled burst
  presentation round call `anim::presentedShot`; dry fire, reload and bolt do not.
  No server shot packet, pellet count, cadence, damage, sound or shell trigger changed.
- `J/client/model/functional/MuzzleFlashRender.java:46–53`: timestamp the real wall
  clock, then pick a new random angle `float(Math.random()*360)` per round. Java has
  one shared last-shot mark, not a list of simultaneous flashes. Our value-only mailbox
  holds at most one latest mark; destructive drain prevents multipass event replay.
- `MuzzleFlashRender.java:113–115` uses **age > 50 ms**. Per the user's clarification,
  it **renders at exactly 50 ms and is gone at 51 ms**, not an `>=50` expiry.
- `MuzzleFlashRender.java:60–72`: capture the full muzzle pose/normal on the first
  rendered frame after a shot, not the shot-time pose. Hold it fixed until the next
  shot; **do not follow subsequent animated muzzle motion while this flash is visible**.
  The elapsed clock still starts at the shot; a first render after 50 ms does not revive it.
- `MuzzleFlashRender.java:69–98`: base scale is `0.5 * configuredScale`, multiplied
  by `age/25` for the first 25 ms. Thus for configured scale 1: scales at 0, 12.5,
  25 and 50 ms are 0, 0.25, 0.5 and 0.5. Background uses `S * Rz(angle) * T(0,-1,0)`;
  glow uses half that scale and `T(0,-0.9,0)`, same angle and texture.
- `J/client/model/SlotModel.java:16–20` creates one south-facing textured quad in a
  part at `(8,24,-10)` pixels. After its cube and part translations, local corners
  run from `(-0.5,0.5,-0.03125)` to `(0.5,1.5,-0.03125)` blocks. The shader/material
  supplies translucency; the glow is an additive `energySwirl(texture,1,1)` layer,
  not a replacement alpha/cutout sprite. The fixed whole-tile UV shift repeats the
  same image; it is not a request for a time-scrolling texture.
- `SlotModel.java:20` and `J/client/model/bedrock/BedrockPart.java:61–75` force packed
  sky/block light `(15,15)` for **both layers**. There is no environmental light source.
- `MuzzleFlashRender.java:107–111` excludes shadow and !isSelf. The existing local
  first-person hand pass is our only draw entry; no world, remote or shadow hook added.
  Java also enables own third-person effects in `ItemInHandLayerMixin.java:30–45`;
  that scope is intentionally deferred here.

## Pack fields and resolution

Gun display `assets/<namespace>/display/guns/<path>.json`:

```json
"muzzle_flash": {
  "texture": "example:flash/custom",
  "scale": 1.0
}
```

`muzzle_flash` and `texture` may be absent/null; no flash then. Scale defaults to 1.
Source: `J/client/resource/pojo/display/gun/MuzzleFlash.java:6–18`,
`GunDisplayInstance.java:617–621`. Non-finite scale is rejected before matrix generation.
Texture resolves to `assets/example/textures/flash/custom.png`, using the registry's
existing **Direct** lookup precedence (Java `GunDisplay.java:272–273` applies its
texture FileToIdConverter). No hard-coded gun/namespace or fallback flash texture.

Example only: `A/assets/tacz/display/guns/ak47_display.json:48–51` uses
`tacz:flash/common_muzzle_flash`, scale 0.75. Its `muzzle_flash` locator is under
`positioning2`, pivot `(0,8.55,-21.325)` pixels in `geo_models/gun/ak47_geo.json:529–535`.
The production path uses arbitrary loaded gun settings, not these example IDs.

## Implementation and coordinate spaces

- `src/pack/GunDisplay.h`, `GunPackParser.cpp`: typed optional flash settings.
  `src/pack/MuzzleAssets.*`: actual PNG resolution without substitutes.
- `src/model/MuzzleFlash.h`: pure ramp, boundary, SlotModel geometry/layers, capture,
  latest-shot mailbox, scope invalidation and read-only offset-cache logic.
- `src-client/client/gameplay/ClientShooter.cpp`: one presentation call after the
  existing successful-shot gates, plus one per burst follow-up, not once per packet
  times burst count. Burst marks retain the originating cosmetic epoch to reject
  old-dimension follow-ups without altering existing animation/sound/recoil timing.
- `src-client/client/animation/GunAnimation.*`: wall-clock/random mark publication
  under the existing shell scope/mutex, no retained native player/item pointers.
- `src-client/client/render/GunRenderer.cpp`: existing signature-checked
  `ItemInHandRenderer::renderFirstPerson` path, `BoneFrame`, `modelView`, uploads,
  per-gun/resource GPU cache and typed `Mesh::renderMesh` call. Geometry and PNG upload
  once per resource scope, never per flash/frame. Entity/blend draws use original RGBA;
  only the user-selected RTX `cutout` experiment binds the shell/gun cutout-mask image.

First rendered capture = `modelView * BoneFrame.world[muzzle_flash]`, which includes
the complete posed ancestor chain, camera-bone rotation, hand-turn residual and gun
placement/constraint. The first-person root flip is already present; no second flip.
Cache no native camera basis or projective matrix. Each subsequent draw prepends
the current first-person camera base and current `inverse(Pnative)*Pitem` correction,
as with the accepted view-frame shells; the cached locator pose itself never changes.
Functional locator cubes are deliberately hidden by gun visibility, so the flash uses
ancestor visibility rather than treating that artificial hide as no locator.

World exit, dimension change, gun/slot switch (including same-ID slots), resource
owner/pipeline/sampler change, pack generation and disable invalidate active marks,
cached resources and/or pending requests using the existing shell plumbing. Unlike
Java's global mark, no old flash can reappear after switching guns. This stronger
cleanup follows the explicit task requirement. Missing settings/locator/file logs
once per gun/resource scope; there is no substituted texture or alternate origin.

## Full-bright layers and backend acceptance

Normal/deferred (and RTX `entity`) material adapter: `entity_alphablend` for the background, `charged_creeper`
for the energy layer, both from **`mce::RenderMaterialGroup::switchable()`**, via
the same native material lookup and typed mesh draw path.
Both receive maximum sky/block light and `ignoreLighting=true` draw constants;
no light actor, PBR environment-light injection or global material/depth mutation.
The two layers are drawn before arms, after the gun and shells. Arms establish their
own shader constants; shell lighting and Lua ejection remain unchanged.

**Live status:** normal/deferred entity rendering is user-accepted; RTX entity transparency
fails on both layers. RTX experiment alpha edges, depth and full-bright appearance await
the user's live check; `blend` intentionally has no additive energy response. Native material
names/descriptors and a successful compile are **not** proof of GPU shader parity.
`[muzzle-material]` reports the selected native blend/depth descriptor once per resource
scope; `[muzzle-backend-open]` reports unavailable materials, constants, texture upload
or mesh as an acceptance blocker. No backend is intentionally skipped and no silent
fallback is used. The explicit RTX experiment below is the only block-material/cutout/
ordinary-alpha energy substitution; it is not a final rendering decision.

### Material-group fix and user-approved differences (2026-11-02)

The fresh, fully analysed **Education copy** opened successfully in IDA MCP.
Its native material loader (`0x1024660d0`) loads `materials/common.json` into the
common group and `materials/fancy.json` / `sad.json` into the switchable group.
Windows 1.26.51 confirms the same split in loader `0x1407e67f0`: common object
`0x151e3b2e8`, switchable object `0x151e3b468`. Entity/beam consumers pass the
switchable interface (`0x151e3b488`) to the material-pointer constructor.

Installed Windows evidence is under `data/resource_packs/vanilla/materials/`:
`common.json` excludes `entity.material`; `fancy.json` includes it. The actual
definitions are `entity_alphablend:entity` (`entity.material:284–309`) and
`charged_creeper:entity_static` (`:478–489`). Looking them up through `common()`
created unresolved placeholders, explaining **both** original material failures.
The fix uses switchable for both, without bypassing the native-pointer check.

User-approved native-versus-Java differences:

- **Background culling:** native `entity_alphablend` culls back faces; Java
  `entityTranslucent` uses `NO_CULL`.
- **Background edge/depth behavior:** native background has no alpha < 0.1 discard;
  Java discards those texels. Native near-transparent edge texels still write depth.
  We retain the original RGBA image, not a cutout-mask texture. Neither chosen
  native definition disables depth writes; do not substitute the beacon's different
  depth/alpha-write policy or mutate shared render states.
- **Glow shader:** `charged_creeper` uses textured **One/One additive blending**,
  no culling, repeat addressing, `USE_UV_ANIM` and native `ALPHA_TEST`. Its exact
  shader cutoff/filtering/lighting details are **not asserted equal** to Java
  `energySwirl` (which discards alpha < 0.1). These native shader differences are
  accepted; no invented native cutoff value or exact GPU-parity claim.
  `entity_beam_additive` is not used: it has `NO_TEXTURE` and SourceAlpha/One blending.

**UV constants:** Java TACZ calls `energySwirl(texture,1,1)` with fixed offsets.
Before each native layer draw, the existing typed `ActorShaderManager` overload
receives `uvScale=(1,1)` and `uvAnim=(offsetU,offsetV,scaleU,scaleV)`:
background **`(0,0,1,1)`**, glow **`(1,1,1,1)`**. The glow's whole-tile offset repeats
the same texture through its Repeat sampler. No elapsed-time scrolling, random UV
offset, UV rotation, native creeper animation or UV scale ramp is added. Per-draw
publication avoids inheriting another entity's UV constants. `[muzzle-material]`
also reports the chosen UV tuple once per resource scope.

**Lighting:** retain sky/block `(15,15)`, white block-light color and
`ignoreLighting=true`, through the same `getLightTexture()` + full-bright shader
setup used by the gun's block-compatible path and arms. No new evidence identifies
a null light texture; its independent diagnostic remains authoritative for the retest.
Do not replace full-bright with player/environment lighting or invent a dummy light.

**Material-group-fix stage (historical):** all backends attempted the same switchable
entity materials, with cache invalidation on pipeline/resource changes. Normal/deferred
were subsequently user-accepted, but both RTX layers still blackened transparent texels.
The explicitly selected RTX experiment below supersedes that RTX material choice only.
No new hook, version bump, deployment or game launch.

### RTX-only material experiment (2026-11-02; final choice pending)

User live test of `c1b1c48`: `/taczmuzzle layer background` **and** `energy` each
show black transparent texels under RTX. The gun's block blend/cutout path and shell
block cutout path render alpha correctly; normal/deferred flashes remain correct.
This establishes that both entity layers fail in this setup, not the exact native
upload/hit/compositing cause. No new native/GPU-parity claim is made.

Client-local `/taczmuzzle rtx <blend|cutout|entity>` affects **only `lighting==1`**:

| Option | Both layers draw with | Texture | Intentional experimental difference |
| --- | --- | --- | --- |
| `blend` (**default**) | `gunMaterial(7,...)`: moving-block `RenderlayerBlend` | Original RGBA | **Loses additive glow**: energy becomes ordinary alpha blending. |
| `cutout` | `gunMaterial(6,...)`: moving-block `RenderlayerAlphatest` | Java alpha-0.1 mask, as shells | **Hard edges**, no fractional-alpha blend or additive glow. |
| `entity` | Background `entity_alphablend`, energy `charged_creeper`, switchable group | Original RGBA | Original comparison path; both layers failed the RTX live test. |

Block modes use the gun's typed full-bright `ActorShaderManager::setupShaderParameters`
overload: sky/block `(15,15)`, white block light, alpha `1`, `ignoreLighting=true`,
UV scale `(1,1)` and UV animation **`(0,0,1,1)` on both layers**. The existing upload
path creates the Java-0.1 compatibility mask for fractional alpha; if the image is
already binary, `cutoutTexture` aliases the original, just as for shells. RTX `entity`
and normal/deferred retain the original background/energy UV tuples and entity materials.
No shared material mutation, gun/shell path change, new shader or hook.

All choices keep full-bright, pack source image/geometry, rotation, two-layer sizes,
shot timing, first-render capture and lifecycle. `/taczmuzzle layer` works with each.
The RTX option is memory-only; it resets to `blend` on world exit, even without GPU
resources, and on mod disable. Gun/resource/backend changes do not reset it. Valid
commands give feedback; one `[muzzle-rtx]` line is emitted per actual change/reset.
Invalid values leave it unchanged. No gameplay/server/network/configuration effect.

`[muzzle-rtx-draw]` records each actually submitted layer's selected/native material,
texture and UV tuple **once per world/option/layer** (at most six lines while comparing
all three options), not per shot, gun or resource rebuild. Skipped layers do not consume
their log. `[muzzle-resolution]` describes the actual selected route on the first
eligible world draw attempt. A missing selected native material (including absent
`RenderMaterialInfo::mPtr`), asset or light emits `[muzzle-rtx-open]` once per world/option
and draws no RTX flash: **no silent cutout/entity fallback**. A submitted draw is not
proof of GPU appearance. The user decides which option, if any, to keep after live testing.

### Live failure and diagnostic follow-up (2026-11-01)

The hi2 `logs/2026-11-01.3.log` records successful flash PNG uploads for AK47,
M870 and HK416D, followed by `[muzzle-backend-open]` and no `[muzzle-material]`.
Both material calls execute unconditionally, and neither reached its native descriptor
log. Thus both attempted materials lacked a native `RenderMaterialInfo::mPtr` at that
site. The old combined error does **not** establish whether the light texture was null.

The first follow-up (`91692ef`) was **diagnostic-only, not a rendering fix**. On the first eligible flash
attempt in each world, three `[muzzle-resolution]` lines independently report background,
energy and light. Material lines include group/name and distinguish `missing-info`,
`missing-native` and `resolved`; the light line names `IClientInstance::getLightTexture`.
The existing per-gun/resource backend error now also lists all three booleans and the
backend (`0=normal`, `1=RTX`, `2=deferred`). These diagnostics do not require `/taczmuzzle`.
They are intentionally not reset by gun switches or same-world resource reloads.

Read-only static evidence in the Windows 1.26.51 EXE:

- `entity_alphablend`: file offset `0xec8352d`, VA `0x14ec8452d`.
- `entity_beam_additive`: file offset `0xec53202`, VA `0x14ec54202`.
- `beacon_beam_transparent`: VA `0x14ebd1570`.
- Native callers pass these names through the material-pointer constructor at
  `0x1452f1d30`, which delegates to the supplied group's virtual `getMaterialInfo`.
  These strings do not prove that a replacement resolves through `common()` or has
  Java's required blend/depth/shader behavior. No replacement is selected on that basis.

At that time Education-copy IDA MCP investigation was blocked: `idb_open` lost its
connection (`WinError 10054`); the GUI attempt did not register within 30 seconds,
and `idb_list` exposed no session. Only the five explicitly authorized stale unpacked
Education files were removed; the `.i64` was preserved. No Windows IDB was opened
in IDA. Intermediate evidence is recorded in
`C:\Users\MRUIAW\AppData\Local\Temp\opencode\muzzle-material-findings.md`.

That diagnostic-only commit left material selection, full-bright setup, capture/timing and rendering unchanged;
no guard bypass, new hook, shared-state mutation or opaque/cutout fallback was added.
The later fresh-copy investigation and approved group fix above supersede the
investigation blocker. **0.4.17 remains unaccepted until live retest.**

## Suppressor seam — deliberate difference

`model::muzzle::suppressedByAttachment()` currently returns false. Stage 7 will plug
the muzzle attachment's `SilenceModifier` boolean into this single gate, matching
`MuzzleFlashRender.java:120–135`. Until then, show configured flashes regardless of
silencer status; do not guess suppression from sound paths, gun names or texture names.

## Read-only muzzle offset foundation (not gameplay)

`client::render::muzzleOffset()` in `src-client/client/render/GunRenderer.h` returns
an optional **value copy** of `model::muzzle::Offset`: world/selection/resource/dimension
scope, animation frame, gun ID, view-space position and item/world FOVs. No mutable
global vector or native pointers escape. It is absent for stale frames/scopes, missing
locator/FOV data, put-away or no world. No gameplay or tracer currently consumes it.

This cache intentionally differs from the flash pose: it follows the **current posed
muzzle each rendered frame**, even without a shot/flash texture. Match
`J/client/renderer/item/GunItemRendererWrapper.java:234–250`:

```text
view = (locator.x, locator.y,
        locator.z * tan(itemFov / 2) / tan(worldFov / 2))
```

Angles are converted from degrees. Item FOV is the gun's actual smoothed render FOV;
world FOV comes from a read-only publication of the existing signature-checked variable
FOV hook (`ClientAim.*`), **not** the hand projection or a new hook. x/y stay unchanged;
do not reuse the draw projection correction, which instead rescales x/y. Cached-offset
access rejects a different animation frame, gun or scope; callers cannot mutate it.

## Bounded diagnostics

Client-only `/taczmuzzle diag 1..64`, `0` stops. Arm after selecting the gun. Same
20-second/session/selection budget pattern as `/taczshell diag`, disabled by default.
At most 64 `[muzzle-request]` lines plus 64 first-render `[muzzle-capture]` lines per
arming. Capture lines include gun, shot serial, trigger/capture wall times, locator's
unprojected view origin, configured/current scale and actual texture ID. No recapture
or per-frame logs. A replaced, expired, cleared, invisible or unavailable request may
have no capture line; origins are not invented before first render.

### Per-layer RTX debug aid (2026-11-02)

Client-only `/taczmuzzle layer <both|background|energy>` selects which muzzle layer
draws. `both` is the default/current two-layer behaviour; use `background` and `energy`
under RTX to report which isolated layer shows black transparent texels, then restore
`both`. This is diagnostic isolation, **not an RTX fix or an approved visual fallback**.
Normal/deferred remain unchanged at the default; an explicit selection applies to all
backends so the same layers can be compared.

The setting is client-local, in memory only, and resets to `both` on world exit (even
if no gun/render resources were loaded) or mod disable. Gun selection, resource reloads
and backend switches do not reset it. Each command gives feedback; each actual change
emits one `[muzzle-layer]` log line, including an automatic reset if needed. Invalid
values are rejected without changing the selection. No server setting or gameplay effect.

Only the deselected layer's `renderMesh` call is skipped. Both selected materials still resolve;
textures, full-bright/UV constants, transforms, timing, first-render pose capture, expiry
and lifecycle are unchanged by this layer toggle. Live result on `c1b1c48`: both isolated
entity layers blacken transparent texels under RTX. The RTX material experiment is separate.

## Validation

Eight synthetic cases cover typed defaults/nulls, missing texture/locator, resolution,
scale at 0/12.5/25/50 ms, visible-at-50/gone-at-51, latest mark and one trigger per
presented round, no new dry/reload/bolt mark, first-render capture/held pose, SlotModel
geometry/layers, all lifecycle scope changes and the per-frame tangent-offset API.
Server and client x64 Release builds passed. The complete suite passed **398 test
cases / 939,368 assertions**, no failures/skips (eight new synthetic muzzle cases).
Client Release configuration remains active. `git diff --check` and UTF-8-without-BOM
checks passed. Those original synthetic/build results did not validate native material
resolution; the subsequent live test failed. Diagnostic follow-up: server/client x64
Release builds passed; **401 cases / 939,393 assertions** passed, no failures/skips,
including three new diagnostic cases. Client Release configuration remains active.
Those diagnostic-only results did not claim material-selection/GPU parity. The group
fix adds synthetic coverage of the actual switchable-group adapter and fixed per-layer
UV tuples; native GPU output still requires live testing.
Final material-group-fix validation: server/client x64 Release builds and test build
passed; **403 cases / 939,406 assertions** passed, zero failures/skips. Client Release
configuration remains active. No version files changed.

Layer-toggle validation (2026-11-02): server/client x64 Release builds and test build
passed; **406 cases / 939,443 assertions**, zero failures/skips. Three new synthetic
cases exercise the production parser, default/draw selection and idempotent reset
without render resources. They do not simulate native command registration or GPU
output. Client Release remains active; no push, deployment or game launch.

RTX-experiment validation (2026-11-02): server/client x64 Release and test builds
passed; **410 cases / 939,559 assertions**, zero failures/skips. Four new synthetic
cases cover parser/default/reset, RTX-only selection, material index/texture/UV routing,
layer-toggle independence and bounded per-world/option/layer logs. These do not validate
native GPU output; the final material choice remains pending the user's live test.
Client Release remains active; version stays 0.4.17.

## Live checklist — user-run, pending

- [ ] First eligible **normal/deferred or RTX entity** shot in a fresh world: three `[muzzle-resolution]` lines show
  background `group=switchable name=entity_alphablend status=resolved`, energy
  `group=switchable name=charged_creeper status=resolved`, and light `status=resolved`.
  These lines occur once per world, not once per backend switch. Any backend error
  still includes its current results (`0=normal`, `1=RTX`, `2=deferred`).
- [ ] AK47 single/AUTO and burst on a burst-capable fixture: brief visible flashes.
- [ ] Hip versus ADS: flash stays at the muzzle without an obvious FOV/scale jump.
- [ ] Fast turns: no flash streak or visibly detached persistent flash.
- [ ] Dry fire and reload: no new flash.
- [ ] RTX experiment: compare `/taczmuzzle rtx blend`, `cutout` and `entity`, each with
  `/taczmuzzle layer both`, `background` and `energy`. Report black texels, soft/hard edges,
  brightness and depth; `blend` cannot retain additive glow. Check `[muzzle-rtx-draw]`.
- [ ] Normal/deferred retain the accepted flash/glow for all RTX-option settings.
- [ ] Exit/rejoin restores layer `both` and RTX option `blend` even without an earlier
  gun draw; repeated identical commands give feedback without another change log.
- [ ] No shot, hit, sound or shell regression.
