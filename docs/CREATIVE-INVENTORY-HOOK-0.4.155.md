# Creative Inventory Catalog Hook in 0.4.155

TaCZ-Bedrock injects all loaded gunpack guns, attachments, and ammo into Bedrock's vanilla `Equipment` creative tab as 15 Java-parity collapsible groups (plus fallback groups for unknown/custom gun or attachment types) without modifying `packs/behavior_packs/tacz_bp/items/*.json`.

## Approved LeviLamina 26.60.9 Hook

One dual-side `MCAPI` hook is installed in `src-server/server/CreativeCatalog.cpp` at `ll::memory::HookPriority::Normal`:

- Header: `mc/world/item/CreativeItemInitializer.h:48-49`
- Declaration:

```cpp
MCAPI void
initializeFromCraftingItemCatalog(::CraftingItemCatalogMergeResult const& craftingItemCatalogMergeResult);
```

- Pure catalog planner: `src/pack/CreativeCatalog.h` (`tacz::pack::buildCreativeCatalog`)
- Lifecycle entry points: `tacz::server::creative::load()` and `tacz::server::creative::disable()`

## Lifecycle Rationale (BDS & Client Integrated Server)

On Dedicated BDS, `CreativeItemRegistry` initialization (`CreativeItemInitializer::initializeFromCraftingItemCatalog`) executes **before** LeviLamina calls `enableAllMods()`. Installing the hook in `TaczMod::enable()` would miss BDS creative catalog registration entirely.

- `TaczMod::load()` runs `reloadGunPacks()` first so gunpack definitions are already loaded, then immediately calls `server::creative::load()`.
- `TaczMod::disable()` calls `server::creative::disable()` to unhook cleanly on shutdown or mod disable.
- Both server (`--target_type=server`) and client (`--target_type=client`, integrated server for single-player / LAN worlds) compile and link `src-server/server/CreativeCatalog.cpp`.

## Group Layout & Java Parity

Groups are appended to `CraftingItemCatalogMergeResult::mEquipmentCategory->mGroups` in canonical Java `ModCreativeTabs` order (omitting any group with 0 entries):

1. **Guns (8 groups + fallback)**: `tacz_pistol` (`tacz:glock_17`), `tacz_sniper` (`tacz:ai_awp`), `tacz_dmr` (`tacz:mk14`), `tacz_rifle` (`tacz:ak47`), `tacz_shotgun` (`tacz:db_short`), `tacz_smg` (`tacz:hk_mp5a5`), `tacz_rpg` (`tacz:rpg7`), `tacz_mg` (`tacz:m249`), and `tacz_gun_other` (only if a loaded gun has an unknown/custom `type`).
2. **Attachments (6 groups + fallback)**: `tacz_scope` (`tacz:scope_acog_ta31`), `tacz_muzzle` (`tacz:muzzle_compensator_trident`), `tacz_stock` (`tacz:stock_militech_b5`), `tacz_grip` (`tacz:grip_magpul_afg_2`), `tacz_extended_mag` (`tacz:extended_mag_3`), `tacz_laser` (`tacz:laser_compact`), and `tacz_attachment_other` (only if a non-hidden attachment has an unknown/custom `type`). Attachments with `index.hidden == true` are skipped.
3. **Ammo (1 group)**: `tacz_ammo` (`tacz:762x39`).

Within each group, items sort by Java `ContentPackOrder`: `ns == "tacz"` first, then other namespaces alphabetically, then `index.sort` ascending, then `id.path` ascending. Each group's header icon uses its preferred representative item if present in that group, otherwise falling back to the first sorted item. Each injected `ItemStack` carries full initial NBT matching `pack::itemUserData` (`GunId`, `GunFireMode`, `GunCurrentAmmoCount`, `HasBulletInBarrel`, optional `HeatAmount`; `AttachmentId`; `AmmoId`).

## ABI Safety Constraints (LeviLamina 26.60.9)

- **Never construct or destroy `CraftingItemCatalogMergeResult`**: `~CraftingItemCatalogMergeResult()` is `MCNAPI`. The hook borrows the caller's instance via `const_cast<CraftingItemCatalogMergeResult&>`, appends groups into `catalog.mEquipmentCategory->mGroups`, and rolls back via an RAII `GroupsRollbackGuard` (`pop_back()` down to `originalSize`) before returning so every appended group is destroyed by `MCAPI CraftingItemCatalogMergeResult::Group::~Group()` / `~Identifier()`.
- **Never default-construct or copy-assign `ItemInstance`**: `ItemInstance()` is server-only (`#ifdef LL_PLAT_S`) and `ItemInstance::operator=` is unimplemented on both sides. The hook prepares all entries as `ItemStack` first, reserves `mGroups` and `Group::mItems` up front, and constructs `ItemInstance` exclusively through `MCAPI ItemInstance(ItemStackBase const&)` and `MCAPI ItemInstance(ItemInstance const&)`.
- **No TLS item-registry lookup**: Base items (`tacz:modern_kinetic_gun`, `tacz:attachment`, `tacz:ammo`) are resolved directly from `this->mItemRegistry->getItem(HashedString{...})` (`MCFOLD` on both client and server), avoiding `ItemRegistryManager` TLS state during catalog initialization.
- **UI slot collection bound**: `pack::validSlotCollectionIndex` raises its defensive upper bound from `4096` to `16384` so creative inventory collections with large gunpacks continue resolving pack item icons while still rejecting pointer-like indices.

## Runtime Self-Check & Fallback

- Startup (`TaczMod::load()`): logs `[creative] CreativeItemInitializer::initializeFromCraftingItemCatalog hook=true|false`. If installation fails, Bedrock runs its native catalog initialization unchanged.
- Missing behavior pack items: if `tacz:modern_kinetic_gun`, `tacz:attachment`, or `tacz:ammo` is absent from `ItemRegistry`, logs `[creative] base item missing in ItemRegistry: <id>` and skips items of that kind without inserting empty groups.
- Exception containment: any exception during catalog planning, stack construction, or group insertion triggers `guard.rollback()` back to `originalSize`, logs a warning, and still invokes `origin(craftingItemCatalogMergeResult)` cleanly on the unmodified vanilla catalog.
- Completion summary: logs `[creative] injected groups=<n> guns=<n> attachments=<n> ammo=<n>` once per `initializeFromCraftingItemCatalog` call.

## SDK Upgrade Checklist

When upgrading LeviLamina beyond `26.60.9`, re-verify on **both** `client` and `server` headers:

1. `mc/world/item/CreativeItemInitializer.h`: `initializeFromCraftingItemCatalog` remains `MCAPI` with the same signature and `mItemRegistry` offset/type.
2. `mc/world/item/CraftingItemCatalogMergeResult.h`: `mEquipmentCategory->mGroups`, `Group::mIdentifier`, `Group::mItems`, `MCAPI ~Group()`, and `MCAPI ~Identifier()` retain layout and `MCAPI` export status.
3. `mc/world/item/ItemInstance.h`: `ItemInstance(ItemStackBase const&)` and `ItemInstance(ItemInstance const&)` remain `MCAPI`, and `ItemInstance()` / `operator=` remain unused.
4. `mc/world/item/registry/ItemRegistryRef.h`: `getItem(HashedString const&)` remains `MCAPI`/`MCFOLD`.
5. Run both `--target_type=client` and `--target_type=server` release builds with `symbol_missing.exe` and confirm `missing: 0, weak: 0` on both sides.
