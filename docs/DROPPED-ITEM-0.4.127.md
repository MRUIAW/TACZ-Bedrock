# Dropped Item Rendering 0.4.127

Dropped TaCZ guns use their `ground` positioning bone and `transform.scale.ground`, including mounted attachments and effective slot adapters. Model-backed ammo uses its ammo display's ground transform. Standalone attachments use the Java attachment ground display transform. The draw applies hover and spin at the interpolated actor position relative to the render camera.

The existing `ThirdPersonGunHook` reports the first non-hand TaCZ world item per render-resource serial through `[3p-nonhand]`, then delegates to the native renderer. The diagnostic can confirm whether item frames enter `ItemInHandRenderer::renderItem` during live verification.

## Hook Inventory

| Hook ID | Source | Native signature | SDK / MC | Export / priority | Symbol and install evidence | CPU phase, thread and gate | GPU path | Ownership and restoration | Live verification | Upgrade check | Fallback |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| `DroppedItemHook` | `src-client/client/render/GunRenderer.cpp` | `void ItemRenderer::$render(BaseActorRenderContext&, ActorRenderData&)` | LL 26.60.7 / MC 1.26.60, `mc/client/renderer/actor/ItemRenderer.h` | `MCAPI`, `LL_TYPE_INSTANCE_HOOK`, Normal | Member-pointer `static_assert`, client and server `symbol_missing.json`, `[drop-render] ItemRenderer::$render hook=true` | Client actor render callback, requires active world, owning client and non-UI `ActorType::ItemEntity`. Reads `mItemStack` first, then the checked `ItemActor::mItem` field. | Buffered rigid meshes, held lighting, cutout or gun blend | World/client/pipeline/pack-scoped cache under `cacheMutex`. Restores the matrix stack before delegating, unhooks on disable. | Normal, Deferred and RTX | Recheck SDK types and typed fields, call-site matrix basis, camera-relative pose and native delegation. | Native render for UI, item frames, ordinary items, 2D ammo, unavailable assets or resources. |

## Upgrade Checklist

| Check | Acceptance |
| --- | --- |
| ABI and imports | Member-pointer assertion compiles. `ActorRenderData` and `ItemActor` use SDK typed field access. Both symbol reports show `missing=0` and `weak=0`. |
| Hook lifecycle | Installation reports `hook=true`. The callback is client-only and detaches on disable. World exit and resource rebuild release cached meshes, textures and materials. |
| Draw and placement | Verify `[drop-render] first draw` and camera-relative movement. Check guns with adapters, standalone attachments, and 3D ammo with `ground` and non-uniform ground scales. |
| Native delegation | Verify ordinary drops, 2D ammo, UI, item frames and a missing model or texture. Record `[3p-nonhand]` during the item-frame check if the call reaches `renderItem`. |
| Backend coverage | Check Normal, Deferred and RTX for lighting, cutout, translucency and resource invalidation. |
