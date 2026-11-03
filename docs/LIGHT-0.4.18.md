# Held gun/arms local lighting — 0.4.18

2026-11-03: code correction tested; live acceptance pending. No version bump.

## Cause and fix

The material 6/7 gun branch and the independent arm draw supplied sky=15,
block=15 and `ignoreLighting=true`. This explicitly replaced local lighting with
full brightness. Borrowing a moving-block material does not set
`MeshContext::isDrawingMovingBlock`: these held draws use generic mesh fallback
actor constants, not the bullet holes' SingleBlock packed-UV1 light contract.
Changing the arms' cached UV1 or borrowing a block PBR index is not the fix.

Both now call the existing native actor-light setup used by held rendering,
`ActorShaderManager::setupShaderParameters(ScreenContext&,
BaseActorRenderContext&, Actor&, float) const`. The signature is asserted.
Sampling is delegated to native code, preserving its player position/AABB,
separate sky/block channels, time-dependent light texture and light-volume data.
The current context/player/frame alpha are forwarded on every drawn frame.
Arms re-run setup **after** shell/muzzle draws, so full-bright muzzle constants
cannot bleed into the arms even with a cached skin/pose. Muzzle rendering itself
is unchanged. There is no backend-only multiplier, new hook, mesh rebuild, hole
change, or material/alpha/FOV/geometry change.

Normal and RTX also use native local-light sampling, as requested; they were not
live-tested during this task. This matches vanilla's lighting **inputs**, not a
claim that our fallback shader is identical to native held-item variant 6.

## Static cross-check

Only project-approved Education IDB/Mach-O and inert hi2 Windows image were used.
Addresses are evidence, never runtime calls/hooks by RVA.

| Path | Education 1.26.33 | Windows hi2 1.26.51 |
| --- | --- | --- |
| Instance actor setup | `0x103b9b480` | `0x141eb5a90` |
| Shared actor sampling/constants | `0x103b9b960` | `0x141eb6120` |
| Chunk sky/block brightness | `0x109d17880` | `0x142d81150` |
| Light-volume lookup | `0x1041b66e0` | `0x1446eb470` |
| Light-texture lookup | `0x1041cb3e0` | `0x14661c780` |
| Held producer's actor-setup call | `0x1040d9db2` → `0x103b9c9a0` | `0x1447b7431` → `0x141eb7110` |

Shared setup samples actor-local block coordinates (including shape-aware samples),
then publishes `TILE_LIGHT_COLOR`, `TILE_LIGHT_INTENSITY` and `BLOCK_LIGHT_COLOR`.
The inspected installed `MeshFallbackPrepass-8fe0a7550de6f279` consumes
`TileLightIntensity` at cbuffer byte 192, independently of MERS at byte 176.
It does not consume SingleBlock's light UV stream. The ordinary held producer
reaches shared actor setup before native `renderObject`/variant-6 submission.

## Validation and live checklist

Server/client x64 Release and test builds passed. **419 cases / 1,244,354
assertions**, zero failures/skips. Two new mock-native routing tests cover
current-context sampling and arm resampling after a full-bright effect;
they do not emulate native lighting or prove GPU output. Client Release active.

Compare the gun/base arms/sleeves with vanilla held items in each backend:

- Enclosed unlit room, open night, daylight, then a nearby light source.
- Walk across a light boundary while the pose/skin stays unchanged; both gun and
  arms must respond, not wait for a rebuild.
- Fire in the dark: muzzle keeps its existing appearance, but arms must not stay
  full-bright afterward. Check reload/ADS, transparent gun sections and sleeves.
- Check dimension/backend changes and rejoin; no stale-light state or menu draw.

No game/server launch, deployment or push was performed. New scene-light,
per-hole emissive and muzzle world-pass research is recorded separately in
external `light-findings.md`; none is implemented by this correction.
