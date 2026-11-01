# 0.4.16 — local first-person shell ejection

Implemented; **待实机验收**. No game launch, deployment or reverse engineering in this
version. Third-person/remote shells wait for Stages 7/8; optional world-physics shells
(collision, bounce, ground persistence) are not implemented.

`J/` = `_reference/TACZ/src/main/java/com/tacz/guns/`.
`A/` = `_reference/TACZ/src/main/resources/assets/tacz/custom/tacz_default_gun/`.

## Java mechanism verified against source

- `J/client/animation/statemachine/GunAnimationStateContext.java:349–365` handles
  `popShellFrom(index)`. `BedrockGunModel.java:145–154` enumerates `shell`, `shell_1`,
  `shell_2`, stopping at the first missing locator. A request creates **one** casing,
  not one per pellet. No shot-event fallback is used.
- `A/assets/tacz/scripts/default_state_machine.lua:231–238` requests index 0 on shoot;
  `manual_action_state_machine.lua:28–50` requests it after the bolt ejection delay.
  `kar98_state_machine.lua:45–71,78–108` also handles delayed empty-reload ejection;
  `m870_state_machine.lua:69` requests the pump/cycle shell. The Lua scripts determine
  timing; there is no hard-coded gun, namespace or animation-name ejection table.
- `J/client/model/functional/ShellRender.java:37–45` samples each random component
  as `float(Math.random() * randomVelocity[i])` and timestamps the request using
  wall-clock milliseconds. The pre-append `size > 128` eviction permits **129 records
  per window**. This implementation uses the same active cap. The bounded transit
  mailbox also holds at most 129 requests per window; merging into active state evicts
  old entries to retain the 129 active cap (at most 258 records while awaiting a drain).
- `ShellRender.java:63–118` expires when `now - requestTime > long(livingTime * 1000)`;
  the multiplication is float. The full posed locator transform is captured on its
  **first visible render**, not at request time. Later gun animation does not recapture it.
  For elapsed seconds `t`, displacement is `(initial + random) * t + 0.5 * acceleration * t²`.
  The velocity addition is float before double promotion. Apply translation `(-x,-y,+z)`,
  then X-negative/Y-negative/Z-positive degree rotations `angularVelocity * t`, then
  `(0,-1.5,0)` before generic ammo-shell geometry. No collision, bounce or world actor.
- `ShellRender.java:132–149` excludes shadow passes and non-self gun rendering;
  `GunItemRendererWrapper.java:201–230` enables self effects during first-person gun draw.
  The selected scope here is **local first person only**, even though Java can enable
  its own player's third-person held-item effects too.

## Exact pack fields

Gun display `assets/<ns>/display/guns/<path>.json`:

| `shell` field | Java default |
| --- | --- |
| `initial_velocity` | `[8,5,-0.5]` |
| `random_velocity` | `[2.5,1.5,0.25]` |
| `acceleration` | `[0,-20,0]` |
| `angular_velocity` | `[-720,-720,90]`, degrees/second |
| `living_time` | `1.0`, seconds |

Missing `shell` means no effect; an empty object uses these defaults. Sources:
`J/client/resource/pojo/display/gun/ShellEjection.java:7–20`,
`client/resource/serialize/Vector3fSerializer.java:11–23`.

Ammo ID comes from gun data `ammo`; its ammo index points to a display in
`assets/<ns>/display/ammo/<path>.json`. That display's `shell.model` and `shell.texture`
select `geo_models/<path>.json` and `textures/<path>.png` respectively. Display lookup is
Listed; model/texture lookup is Direct, preserving the established Java pack precedence.
Sources: `J/client/resource/pojo/display/ammo/AmmoDisplay.java:24–26`,
`client/resource/index/ClientAmmoIndex.java:205–221`.

Example only, not special-cased: AK47 display sets velocity `[5,2,1]`, random `[1,1,0.25]`,
acceleration `[0,-10,0]`, angular `[360,-1200,90]`, life 1 s (`A/.../display/guns/ak47_display.json:57–68`).
Its ammo display selects `tacz:shell/762x39_shell` model/texture (`display/ammo/762x39_display.json:16–19`).

Missing/invalid settings, locator, model or texture produces no substitute shell and a
one-time diagnostic for that gun/scope. Invalid/non-finite settings are rejected before
matrix generation. Shell geometry supports both new-format models and Java's legacy
`geometry.model` box-UV layout, without enabling legacy gun geometry globally.

## Implementation and coordinate spaces

- `src/pack/GunDisplay.h`, `GunPackParser.cpp`, `GunPackLoader.*`: typed settings and
  ammo shell references. `src/pack/ShellAssets.*`: shared CPU asset resolution.
- `src/lua/AnimationStateMachine.*`: optional client sink at the actual Lua call.
  `src-client/client/animation/GunAnimation.*`: samples random velocity/timestamp once,
  validates contiguous windows, and passes value-only bounded requests to rendering.
  No native actor/item/context pointers are retained in events; sounds are unchanged.
- `src/model/ShellEjection.*`: game-independent analytic math, mailbox, capture/expiry,
  scope and cap. `tests/ShellEjectionTests.cpp` uses synthetic scripts/assets only.
- `src-client/client/render/GunRenderer.cpp`: extends the **existing** signature-checked
  `ItemInHandRenderer::renderFirstPerson` hook; no new native hook or packet. The existing
  posed `BoneFrame.world[locator]` already contains animated ancestor transforms and
  root inertia. The locator's own artificial gun-mesh hide does not hide the functional
  effect; its ancestor visibility still applies.
- Capture `camera-bone rotation * hand-turn residual * first-person placement/constraint
  * posed locator` in **model-view coordinates**. The Java root translation and 180° Z
  flip are already in first-person placement, so do not flip the shell a second time.
  Keep native camera basis and projective correction OUT of the cached pose. Each draw
  uses the current first-person base and the gun's current `inverse(Pnative) * Pmodel`
  correction. Thus `Pnative * correction = Pmodel`, including ADS/model FOV, instead of
  applying tracer-style world-FOV offsets or freezing a world-space ejection origin.
- Mesh/texture upload occurs once per cached gun visual/resource scope, not per casing
  or frame. Generic shell geometry has no gun magazine/attachment functional behavior.
  Cache identity includes gun ID: guns sharing a display can still select different ammo shells.
  Shells use the existing cutout-compatible texture/material path, even if the gun uses
  the blended material. Cached transforms vary per instance; geometry remains immutable.

## Lifecycle and deliberate scope differences

Selection epoch changes at the start of a gun/slot switch, including the same gun ID
in another slot. It clears pending events and invalidates active shell queues; no old
put-away model can create new shells after the switch. World exit uses the existing
early GPU-release path. Dimension changes invalidate events/queues; stale published
poses cannot consume a newer scope's requests. Resource-owner/backend/sampler changes
release GPU resources, active shells and pending requests; pack registry generation
also invalidates the render cache. This is not a new pack hot-reload command.

**Java switch nuance:** its queue is owned by the cached `BedrockGunModel`/window;
`ShellRender.java` does not explicitly clear it on each switch. Hidden models stop
drawing, and old shells expire when that model renders again. This version follows
the user's explicit, stronger **clear-on-switch** requirement, not a claim that Java
unconditionally clears. First-person-only scope and lifecycle clears are the supplied
decisions. No world-space shell physics, remote effects or projectile gameplay changes.

## Backend handling and open acceptance

Normal, deferred and RTX all use the same existing native `Mesh::renderMesh` overload,
buffer upload, cutout texture compatibility and gun shader setup. The GPU cache key
includes world/client/resource owners/framebuilder/backend; no backend is deliberately
skipped and no new global material/depth state is patched. The shared gun lighting
adapter is retained; this is not a new lighting/emissive implementation.

All three backends **must pass live acceptance**. Compilation and matrix tests cannot
prove actual GPU lighting/depth/alpha behavior. `[shell-backend-open]` reports material,
mesh or upload failure as an acceptance blocker rather than silently choosing another
renderer or disabling a backend. Any observed rendering mismatch remains open.

## Opt-in bounded diagnostics

Client-only command: `/taczshell diag 1..64`; `0` stops. Arm after selecting the test gun.
The budget expires after **20 seconds**; world/dimension/selection clears disarm it.
There is no continuous per-frame shell log.

- `[shell-request]`: gun, window/locator, wall-clock request time and lifetime. Origin
  is explicitly awaiting first visible render, because Java does not capture it yet.
- `[shell-capture]`: corresponding request time, actual capture time, locator, resolved
  view and world-equivalent origins, lifetime. View/world diagnostic coordinates include
  the current model-to-native-FOV correction; world origin is diagnostic only, NOT a
  stored physical shell origin. Missing assets report unresolved instead of fake coordinates.
- At most **64 request + 64 capture/result lines per arming**. An expired/evicted/cleared
  request or one whose ancestor never becomes visible has no capture line. Ordinary
  missing-piece notices are separately one-time, not one line per shot.

## Live checklist — user-run, pending

- [ ] AK47 single/AUTO and a scripted burst fixture: one shell per Lua request, correct
  shell mesh/texture, direction, spin and about 1 s lifetime. Do not change AK47's modes
  just to enable a burst test; use an existing burst-capable gun/fixture as appropriate.
- [ ] Kar98 bolt: delayed ejection rather than shot-time; empty-reload ejection follows Lua.
- [ ] M870 or another pump/cycle shotgun: one casing per script request, not per pellet.
- [ ] ADS/FOV and rapid turns: locator follows the published pose at first capture;
  existing casings remain in the view frame and continue the cached trajectory.
- [ ] Gun/slot switch, same-ID switch, world rejoin and dimension change: no stale casings
  or duplicated events; menu remains safe; resource/pipeline changes rebuild caches.
- [ ] **Normal, deferred, RTX**: visible textured 3D casings with correct alpha, depth,
  scale and lighting; report any mismatch as open, not accepted fallback.
- [ ] No firing cadence, bullet drive, hits, recoil or sound regression; third person
  and other players show no new shell effect. No collision/bounce/ground persistence.

## Validation

Synthetic tests cover schema/defaults, missing assets, legacy shell layout, one request
per scripted call/delayed cycle, Java motion at start/mid/end, float rounding/handedness,
first-visible capture, strict wall-time expiry, per-window 129 cap, destructive mailbox
drain, scope invalidation, posed ancestors/FOV math and bounded diagnostics.
Server and client x64 Release builds passed. The final test run passed **390 test cases /
939,170 assertions**, with no failures or skips; nine cases are synthetic shell tests.
Client Release configuration remains active. `git diff --check` passed; release docs
are UTF-8 without BOM. Normal/deferred/RTX live acceptance remains pending.
No push, deployment or game launch.
