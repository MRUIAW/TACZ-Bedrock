# TaCZ Custom Blocks Hooks (0.4.163)

This document records the LeviLamina 26.60.9 hooks introduced in `src/block/WorkbenchBlock.cpp` and `src-server/server/TaczBlocks.cpp` for `tacz:target`, `tacz:statue`, `tacz:gun_pegboard`, `tacz:glow_gun_pegboard`, `tacz:gun_display_case`, `tacz:ammo_storage`, `tacz:ammo_storage_gold`, and `tacz:ammo_storage_diamond`.

## 1. `Block::clip` (`MCAPI`, Client + Server)

- **Symbol / Signature**:
  ```cpp
  using BlockClipWithShapeFn = HitResult (Block::*)(
      BlockSource const&,
      BlockPos const&,
      Vec3 const&,
      Vec3 const&,
      ShapeType,
      optional_ref<GetCollisionShapeInterface const>
  ) const;
  ```
- **Hook Name**: `WorkbenchBlockClipHook` (`static_cast<BlockClipWithShapeFn>(&Block::clip)`)
- **Intercepted Shapes**: `ShapeType::Outline`, `ShapeType::Collision`, `ShapeType::CollisionForCamera`
- **Intercepted Blocks**:
  - `tacz:target` -> `model::blocks::targetShapeBoxes(cardinal, part, stand)` (returns `HitResultType::NoHit` when `part == 1 && !stand`)
  - `tacz:gun_pegboard`, `tacz:glow_gun_pegboard` -> `model::blocks::pegboardShapeBoxes(cardinal, shape)` (exact 2-box L-corner or 1-box straight plate ray-AABB clip)
  - `tacz:gun_display_case` -> `model::blocks::displayCaseShapeBoxes(cardinal, locked, shapeType == ShapeType::Outline)` (12px solid when locked; 3px back panel for `Outline` and 5-box hollow U-frame for `Collision` when unlocked)
- **Fallback**: Any other block or `ShapeType` delegates directly to `origin(region, pos, A, B, shapeType, entity)`.

## 2. `GameMode::$startDestroyBlock` & `SurvivalMode::$startDestroyBlock` (`MCAPI`, Client + Server)

- **Signatures**:
  - `bool (GameMode::*)(BlockPos const&, uchar, bool&)`
  - `bool (SurvivalMode::*)(BlockPos const&, uchar, bool&)`
- **Hook Names**: `WorkbenchStartDestroyBlockHook`, `WorkbenchSurvivalStartDestroyBlockHook`
- **Behavior**:
  - Ignored when main hand holds a gun (`nbt::readGun(player.getSelectedItem())`), since guns consume left-click.
  - When targeting `tacz:gun_pegboard`, `tacz:glow_gun_pegboard`, or unlocked `tacz:gun_display_case`, computes eye ray (`player.getEyePos()`, `player.getViewVector(1.0f)`) against the block's slot plane and checks `DecoratedPotBlockActor::mSherdItemNames` (`tacz_pegboard:` / `tacz_case:`) to verify whether the aimed slot is occupied.
  - If occupied: sets `hasDestroyedBlock = false`, invokes `serverPegboardDestroyHandler` / `serverDisplayCaseDestroyHandler` on the server to pop/remove only that slot's item, and returns `false` to cancel block mining.
- **Fallback**: Unoccupied slots, locked display cases, non-matching blocks, or gun-in-hand delegate directly to `origin(pos, face, hasDestroyedBlock)`.

## 3. Comparator Output: `CircuitSystem::evaluate` (`MCAPI`, Replaced `MCFOLD` `BlockType::$hasComparatorSignal`/`$getComparatorSignal` in `0.4.164`)

- **Why the `0.4.163` comparator hook crashed clients on join**:
  - `BlockType::$hasComparatorSignal` (`BlockType.h:1137`) and `BlockType::$getComparatorSignal` (`BlockType.h:1139`) are `MCFOLD` (`Identical COMDAT Folding` with `BlockType::$isSlabBlock`, `vtable[29]`, `+0xe8`, and other trivial base methods returning `false`/`0`).
  - When a client joined the server and built `BlockItem` entries from `StartGamePacket` properties, hooking `&BlockType::$hasComparatorSignal` hijacked `BlockType::$isSlabBlock()` and returned `true` for `tacz:ammo_storage*`, causing `SlabBlockItem` to dereference out-of-bounds `+0x380` on a non-`SlabBlock` `BlockType*` (`0xC0000005`).
- **`0.4.164` Replacement (`AmmoStorageCircuitEvaluateHook`)**:
  - **Signature**: `void (CircuitSystem::*)(BlockSource*)` (`&CircuitSystem::evaluate`, `MCAPI`)
  - **Behavior**: On the server (`region && !region->getLevel().isClientSide()`), scans `mSceneGraph->mAllComponents` and `mSceneGraph->mPendingAdds` for active `ComparatorCapacitor` instances whose rear input (`mDirection` -> opposite block, or 1 opaque full block further if not already max-powered) is `tacz:ammo_storage*`. Sets `cmp->mRearAnalogStrength` (`0..15`) and `cmp->mHasAnalogBeenSet = true` before `origin(region)` runs, and resets `mRearAnalogStrength = -1` once the comparator is no longer driven by an ammo storage.

## 4. JSON Definition Fallbacks (`LoadWorkbenchBlockDefHook`)

- `tacz:gun_pegboard`, `tacz:glow_gun_pegboard`, and `tacz:gun_display_case` first attempt injection with `format_version: "1.26.20"` (multi-box `minecraft:collision_box` arrays for L-corners and unlocked U-frame).
- If `BlockDefinitionGroup::loadResource` rejects `1.26.20`, each falls back cleanly to `format_version: "1.21.80"` with single-box `collision_box` while `Block::clip` still supplies exact multi-box ray clipping.

## 5. Self-Check Log Tags

- `[wb-block] load hooks loadResources=... digestServer=... cacheData=... blockUse=... baseUseItem=... clip=... startDestroy=... survivalStartDestroy=... circuitEval=...`
- `[wb-block] BlockDefinitionGroup::loadResources injected=... id=... blockId=... multiCollision=... defs=...`
- `[wb-render] BlockGraphics::initBlocks registered ... workbenches + target + statue + 2 pegboards + display_case + 3 ammo_storage`
