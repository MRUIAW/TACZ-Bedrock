# 0.4.17 — local first-person muzzle flash

Initial implementation **failed live acceptance: no flash drawn**. No new hook,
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
  once per resource scope, never per flash/frame. Both draws use the original RGBA
  texture, not the shell/gun cutout-mask compatibility image.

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

Native material adapter: `entity_alphablend` for the background, `charged_creeper`
for the energy layer, via the same native material lookup and typed mesh draw path.
Both receive maximum sky/block light and `ignoreLighting=true` draw constants;
no light actor, PBR environment-light injection or global material/depth mutation.
The two layers are drawn before arms, after the gun and shells. Arms establish their
own shader constants; shell lighting and Lua ejection remain unchanged.

**Failed live / unresolved:** normal, deferred and RTX material/shader equivalence,
alpha edges, additive energy response, depth and full-bright appearance. Native material
names/descriptors and a successful compile are **not** proof of GPU shader parity.
`[muzzle-material]` reports the selected native blend/depth descriptor once per resource
scope; `[muzzle-backend-open]` reports unavailable materials, constants, texture upload
or mesh as an acceptance blocker. No backend is intentionally skipped; there is no
cutout, single-layer or ordinary-alpha glow fallback. Any observed mismatch must stay
open rather than be accepted as an approximation.

### Live failure and diagnostic follow-up (2026-11-01)

The hi2 `logs/2026-11-01.3.log` records successful flash PNG uploads for AK47,
M870 and HK416D, followed by `[muzzle-backend-open]` and no `[muzzle-material]`.
Both material calls execute unconditionally, and neither reached its native descriptor
log. Thus both attempted materials lacked a native `RenderMaterialInfo::mPtr` at that
site. The old combined error does **not** establish whether the light texture was null.

The follow-up is **diagnostic-only, not a rendering fix**. On the first eligible flash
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

Required Education-copy IDA MCP investigation is blocked: `idb_open` loses its
connection (`WinError 10054`); the GUI attempt did not register within 30 seconds,
and `idb_list` exposes no session. Only the five explicitly authorized stale unpacked
Education files were removed; the `.i64` was preserved. No Windows IDB was opened
in IDA. Intermediate evidence is recorded in
`C:\Users\MRUIAW\AppData\Local\Temp\opencode\muzzle-material-findings.md`.

Material selection, full-bright setup, capture/timing and rendering remain unchanged;
no guard bypass, new hook, shared-state mutation or opaque/cutout fallback was added.
Normal remains blocked, and deferred/RTX remain explicitly unsupported until the
material investigation and live validation succeed. **0.4.17 is not accepted.**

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
No material-selection parity test is claimed: selection remains unchanged and blocked.

## Live checklist — user-run, pending

- [ ] AK47 single/AUTO and burst on a burst-capable fixture: brief visible flashes.
- [ ] Hip versus ADS: flash stays at the muzzle without an obvious FOV/scale jump.
- [ ] Fast turns: no flash streak or visibly detached persistent flash.
- [ ] Dry fire and reload: no new flash.
- [ ] Normal, deferred and RTX: visible flash/glow, not an opaque square or dark sprite.
- [ ] No shot, hit, sound or shell regression.
