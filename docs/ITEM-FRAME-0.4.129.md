# Item Frame Rendering 0.4.129

Normal and glow item frames display TaCZ guns with their installed attachments and effective slot adapters, standalone attachments, and model-backed ammo. Guns and ammo use the Java `fixed` positioning bone and `transform.scale.fixed`. Standalone attachments use the Java fixed display rotation. The frame surface transform uses Bedrock `facing_direction`, the block actor's item rotation, and a half-block scale.

The Windows x64 release client build with the matching MC 1.26.60 link data reported `missing=0` and `weak=0`. If a worktree still resolves older Bedrock link data, refresh its XMake repository with `xmake repo -u`, clear cached configuration with `xmake f -c`, and rebuild.

## Hook Inventory

| Hook ID | Source | Native signature | SDK / MC | Export / priority | Symbol and install evidence | CPU phase, thread and gate | GPU path | Ownership and restoration | Live verification | Upgrade check | Fallback |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| `ItemFrameGunHook` | `src-client/client/render/GunRenderer.cpp` | `void BlockActorRenderDispatcher::render(BaseActorRenderContext&, BlockSource&, IVanillaRenderBlockActorComponent&, Block const&, Vec3 const&, BlockPos const&, bool, mce::MaterialPtr const&, mce::ClientTexture const*, int, std::optional<dragon::RenderMetadata>)` | LL 26.60.7 / MC 1.26.60, `mc/client/renderer/blockactor/BlockActorRenderDispatcher.h` | `MCAPI`, `LL_TYPE_INSTANCE_HOOK`, Normal | Typed 11-argument overload assertion, client `symbol_missing.json`, and runtime `[frame-render] BlockActorRenderDispatcher::render hook=true` log | Client block actor render callback. Requires the owning client, an active world, the non-alpha pass, and a checked normal or glow item frame block actor. | Buffered rigid meshes, cutout or gun blend, and block lighting. Glow frames and actors with `mIgnoreLighting` use sky and block light 15. | Reads the frame's `ItemInstance` in place. Shares the world/client/pipeline/pack-scoped resource cache under `cacheMutex`, restores pushed matrices on exit, and unhooks on disable. | Pending on Normal, Deferred and RTX. Expect `[frame-render] first draw` once per render-resource serial. | Recheck dispatch overload and metadata ABI, typed frame fields, state lookup, camera-relative block origin and light sampling. | Native render for other blocks, alpha and inactive-world passes, empty frames, ordinary items, 2D ammo, unavailable resources and failed draws. |

## Upgrade Checklist

| Check | Acceptance |
| --- | --- |
| ABI and imports | The 11-argument assertion compiles. `ItemFrameBlockActor` uses SDK typed field access. The client symbol report shows `missing=0` and `weak=0`. |
| Hook lifecycle | Installation reports `hook=true`. Disable detaches the hook, and world exit and resource rebuild release its shared cached meshes, textures and materials. |
| Draw and placement | Check all six facings and each frame rotation. Verify the item stays centered over the backing surface as the camera moves, with one first-draw log per resource serial. Check an installed attachment and its effective adapter, a standalone attachment, and a 3D ammo box with non-uniform fixed scale. |
| Lighting and backends | Compare normal and glow frames in darkness. Check cutout and gun translucency on Normal, Deferred and RTX. |
| Native delegation | Verify the wooden backing remains visible after a 3D replacement, including the native alpha pass. Check empty frames, ordinary items, 2D ammo, and a missing model or texture. |
