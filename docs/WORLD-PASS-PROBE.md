# Temporary 0.4.18 world-pass probe (revert after the live test)

This is diagnostic code, **not bullet holes**. Version remains 0.4.17. Revert the
single `0.4.18-probe` commit after gathering live evidence. No setting is persisted.

## Command and visible test

- `/taczprobe world 1`: enable two quads and re-arm 120 one-second reports.
- `/taczprobe world 0`: stop drawing; re-arm bounded counters only.
- Starts off; world exit/mod disable resets it. Holding/firing a gun is unnecessary.
- Look **level** in first person, with a patterned wall behind the quads and at
  least three blocks of free space. Left quad is centered two horizontal blocks
  ahead of the local player's eye; right quad is 1.2 blocks to the player's right.
  Both are 1x1 blocks, centered at eye height, facing the player, and follow the eye.
- Left: `MovingBlockActorRenderer::mBlockMaterials[RenderlayerBlend]`.
  Right: `RenderMaterialGroup::switchable():entity_alphablend`.
- Both use the same synthetic 64x1 RGBA orange texture, alpha **0→1 from left to
  right**, white vertex tint, maximum sky/block light. No cutout, mask, additive
  material, or fallback. Each quad is submitted once per camera identity/frame
  (up to eight identities); duplicate callback counts remain visible in the logs.

Compare normal, deferred, RTX: the background should show continuously through
the alpha ramp, with no hard cutoff, opaque rectangle, or black replacement.
Check that the transparent edge vanishes and the opaque edge retains orange.
If invisible, do not infer success: retain the material-resolution and submission
counts. Also look for wrong placement, reversed visibility or depth behavior.

## Hook and evidence

Typed `LevelRendererPlayer::$renderEntityEffects(BaseActorRenderContext&)`:
`void (LevelRendererPlayer::*)(BaseActorRenderContext&)`. Both the virtual name and
the exported thunk have exact `static_assert` signature checks. The native
original always runs first with the same argument; there is no RVA or by-value
placeholder hook. This overrides the **primary** `LevelRendererCamera` inheritance
chain, not a secondary listener base. No secondary-base adjustment is applicable.

All probe native queries/draws require the current shooter world token and owning
client. Resources are separate from gun/muzzle caches, released at world exit and
disable, and rebuilt on resource-owner/pipeline/pack-generation changes. Matrices
are pushed/popped; native view and projection are not replaced.

`[world-pass-probe]` reports are emitted once per second, capped at 120 per world
or explicit command re-arm. Completed animation-frame IDs (`Snapshot::frame`)
include zero-call frames; min/max/mean are **raw callbacks per frame**, not a
claim of per-view uniqueness. `firstPersonFrames` counts entry to our existing
first-person hook (including vanilla items); `sameFrameBoth` correlates either
ordering. `duplicateDrawsSkipped` only limits diagnostic overdraw. Backend checks
are the gun renderer's `isRayTracingEnabled` then `isDeferredEnabled` checks.

The effects argument has **no `ViewRenderData` reference**. The probe explicitly
logs `viewFlagsReadable=false`, `shadow=unavailable`,
`drawEntityEffects=unavailable`; it does not guess offsets or retain caller memory.
Material resolution/native blend descriptor is logged once per world when drawing
is first prepared. A resolved material or successful submission is **not** proof
of GPU translucency. Read live appearance together with counts, especially if a
backend yields zero calls. Bounded frame reports include the current frame ID,
backend, pipeline presence, draw toggle, submissions and errors.

## Live checklist

1. Join at default OFF: no quads; collect initial callback reports.
2. Enable, look level at patterned geometry, compare left/right gradients.
3. Hold a gun: check call min/max/mean, zero-call and same-frame counters.
4. Repeat normal/deferred/RTX, retaining logs and screenshots of each.
5. Turn off; rejoin and verify default OFF; visit main menu without a crash.
6. Record any gun/shot/hit/sound/shell/flash regression, then revert this commit.

Build/unit tests cannot establish live callback frequency or GPU blending.
