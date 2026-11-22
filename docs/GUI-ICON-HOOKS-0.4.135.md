# Lower-layer GUI item icons

TaCZ resolves gun, ammo, and attachment pack icons from the NBT on the `ItemStack` supplied to Bedrock's GUI item renderer. This covers third-party callers such as Lamium's Offhand slot, Shulker and Bundle previews, and HeldItem overlay when the caller retains the TaCZ identity.

## LeviLamina 26.60.9 hooks

| Entry point | SDK status | Behavior |
| --- | --- | --- |
| `ItemRenderer::renderGuiItemNew` | `MCAPI` | Draws the `Raw` pack texture as a `16 * scale` UI quad at the supplied position using the caller's screen matrices. The light multiplier tints RGB and transparency sets alpha. A resolvable, renderable custom icon suppresses the separate vanilla foil pass. |
| `ItemRenderer::renderGuiItemInChunk` | `MCAPI` | Checks flat item chunk `2` against the active shared batch and preflights the pack texture. On success it queues the icon and skips the placeholder submission to the item atlas. |
| `MinecraftUIRenderContext::$beginSharedMeshBatch` | `MCAPI` | Runs the native begin, then records the context, batch, alpha, and depth for this render thread. |
| `MinecraftUIRenderContext::$endSharedMeshBatch` | `MCAPI` | Runs the native end first, then submits queued icons through the existing `drawImage` and `flushImages` path. Each icon uses `clamp(itemAlpha * batchAlpha, 0, 1)` and the queued draws follow item z-order, preserving submission order for ties. |

The installed SDK declares `ItemRenderChunkType` as an empty `enum class` with underlying type `int`. Lamium's `src/features/inspection/render/ItemIcon.cpp` assigns `2` to flat icons and puts their opacity and layer in the `atlas.items` batch key. Lamium rebuilds those batches every frame. A caller that replays an existing mesh without resubmitting its stacks gives the hook no icon draws to queue for that replay.

## Fallback and lifecycle

- Vanilla rendering handles ordinary items, unresolved TaCZ identities, unavailable textures, and invalid geometry. A direct material or mesh failure also returns to native rendering.
- Shared interception requires the chunk hook and both batch hooks to install. A flat chunk without a matching active batch or usable pack texture goes through the original chunk renderer. A batch whose resource scope changes before its overlay can be drawn drops the queued draws from that scope.
- The native batch finishes before TaCZ submits its standalone textures. The end hook contains overlay exceptions and expires that batch's queue. Deferred draws hold icon data by value, and world leave and mod disable clear the queues and release their shared texture cache.
- Lamium Target Info and Recipes can pass a synthesized stack or otherwise strip TaCZ NBT. Those entries keep their vanilla icons. If the caller retains NBT and submits that stack to a covered path, the same identity lookup applies.

## Runtime verification

Client enable logs `[gui-icon] renderGuiItemNew=... renderGuiItemInChunk=... beginSharedMeshBatch=... endSharedMeshBatch=...`. The first successful lower-layer draw in each resource scope logs `[gui-icon] first draw path=direct|batch kind=... id=...`.

1. Check all four installation flags, then display a known pack gun, ammo, or attachment through Lamium's Offhand slot, Shulker and Bundle previews, and HeldItem overlay. Compare size, UV orientation, fade, and layering against ordinary item icons in the same views.
2. Check that hotbar, inventory, cursor, and flying item icons still use their existing behavior. Check an enchanted vanilla item and any TaCZ item that produces a separate foil pass.
3. Leave and rejoin a world, then verify that the first-draw log returns for the new resource scope and that the same item draws correctly.
