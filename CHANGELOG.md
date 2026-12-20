# Changelog

All notable changes to this project will be documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.0.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

Versioning rule for this project: versions follow the ported TaCZ release.
`<TaCZ version>-beta.<n>` is the n-th test build of that port; `<TaCZ version>`
without a pre-release tag is the stable release. Upstream TaCZ hotfixes are
folded into the matching version line. Earlier `0.4.x` entries below predate
this scheme and are kept for history.

## [1.2.0-beta.3] - 2026-12-08

Third public test build on Bedrock 1.26.60 / LeviLamina 26.60.14. Adds native gamepad/controller support with full rebinding and UI cursor integration, upgrades to LeviLamina 26.60.14 with live creative inventory updates on `/tacz reload`, adds glTF 2.0 gun animation support, aligns `AttachmentCacheProperty` and all 17 built-in modifiers with Java 1.2.0, and fixes thermal scope flickering, third-party gun pack compatibility, and log spam.

### Added

- **Native Gamepad / Controller Support**:
  - Integrated directly with Bedrock's native controller input pipeline (`InputHandler::tick`, `GamePadMapper::tick`, `IGameController::getNextEvent`) with automatic raw button calibration via `GamePadRemappingLayout::getKeySpriteLocation` and seamless mouse/keyboard ↔ gamepad mode switching.
  - Added full gamepad keybinding customization across all actions (including Shoot/Aim and chord bindings) in the dual-column Settings UI with independent Keyboard and Gamepad conflict checking and Bedrock native gamepad button sprites.
  - Enabled native Bedrock gamepad cursor navigation and interaction across all 4 custom modal UIs (Settings, Refit, Gun Smith Table, Ammo Storage).
- **glTF 2.0 Gun Animation Loader**:
  - Added `.gltf` animation loading fallback when `.animation.json` is absent, matching Java TaCZ 1.2.0 `Animations.createControllerFromGltf` initial-value inversion and `SLERP`/`STEP` interpolation (resolving Suffuse GunSmoke Pack `.gltf` guns).
- **Live Creative Inventory Reload**:
  - Upgraded to LeviLamina `26.60.14` (`>=26.60.14 <26.61.0`) and implemented live creative inventory insertion/pruning on `/tacz reload` for both server and client without requiring a world restart.

### Changed

- **Public API Parity (`AttachmentCacheProperty` & Modifiers)**:
  - Aligned `AttachmentCacheProperty`, `GunData`, and all 17 built-in attachment modifiers with Java TaCZ 1.2.0 (`Issue #5`).
- **Console Log Cleanup**:
  - Demoted verbose per-second render/animation/camera/crawl telemetry, startup hook diagnostics, and missing optional asset notices to `DEBUG`, matching Java TaCZ's clean `INFO` console output.

### Fixed

- **Thermal Scope Entity Highlight Flickering**:
  - Fixed a cross-thread race where `bgfx::Context::frame()` cleared captured thermal entity batches concurrently with world rendering; moved `clearThermalCapture()` onto `LevelRenderer::renderLevel` on the world-render thread.
- **Held-Gun Drop (`Q`) Animation**:
  - Fixed dropping a held gun from the active hotbar slot playing a lingering `put_away` animation and sound before disappearing (while preserving `put_away` when swapping hands).
- **Third-Party Gun Pack Compatibility**:
  - Coerced `nil` track-line indices to `0` in `AnimationStateMachine` to match LuaJ `CoerceLuaToJava` (fixing Pixel-Gun `2sg_state_machine`).
  - Fixed first-person muzzle flash/smoke particle emission (`variable.muzzle_particle_count` injection for Renew-style particle packs).

## [1.2.0-beta.2] - 2026-12-07

Second public test build on Bedrock 1.26.60 / LeviLamina 26.60.12. Introduces the public C++ API & SDK (`tacz::api`) aligned with Java TaCZ 1.2.0, integrates Playback replay compatibility, and fixes several multiplayer, rendering, sound, and UI issues.

### Added

- **Public C++ API & SDK (`tacz::api`)**:
  - Exported the full 4-phase C++ API mirroring Java TaCZ 1.2.0: gun/ammo/attachment item accessors & builders, `IGunOperator` / `IClientPlayerGunOperator`, attachment property cache & custom modifiers (including refit `GunDiagram` integration), `ThirdPersonManager` custom poses, `ResourceManager` external gun pack registration & reload merging, `AnimationController` / `AnimationStateMachine` / glTF interpolators, and server/client events registered on the LeviLamina `EventBus` (including `BeforeRenderHandEvent` and `RenderItemInHandBobEvent::BobView`).
  - Added full Chinese Javadoc-style documentation comments across all public headers in `include/tacz/api/`, `docs/API-SDK.md`, SDK archive packaging (`TACZ-Bedrock-sdk-windows-x64.zip`), and debug self-test commands (`/tacz apitest` and `/taczapi`).
- **Playback Mod Integration**:
  - Added Playback SDK recording and replay channels (`tacz:fp_state` v3, `tacz:fp_trigger`, `tacz:fp_sound`) with unified replay timeline clock, sub-tick interpolation, per-tick movement input delivery, pause/seek-safe ADS and FOV transitions, first-person view-turn inertia spring-back, and third-person/freecam ADS pose support.

### Changed

- Packaging: updated the `lip.toml` display name to `[TaCZ] Timeless and Classics Zero` and refreshed the pack icons (`pack_icon.png`, `icon.png`).
- `/tacz reload`: scoped command execution and feedback strictly to the caller's side (server vs. client) instead of broadcasting across sides.
- Explosive ammo sound: aligned with Java TaCZ 1.2.0 (`tacz.explode`, 64-block linear falloff, pitch `0.7 ± 0.07`, native explosion sound disabled).
- Third-person rendering: aligned minigun body turn with Java `MINI_GUN` and tilted slung weapons with the elytra gliding model.
- Settings UI & HUD: localized the settings menu, restored the default font and HUD scale, raised the thermal highlight budget, and aligned gun-sound mob anger behavior.

### Fixed

- **Multiplayer & Client Stability**:
  - Fixed a remote-client crash when joining servers by keeping stack keys/NBT instead of holding `ItemStack` copies across frames, rebuilding stacks via `reinit` + `setUserData` (avoiding `ItemStack::fromTag` assertions), and scoping the client item registry in frame hooks and forwarded-event tasks.
  - Re-registered `/tacz` commands on every `CommandRegisterEvent` so commands survive registry reuse across world reloads.
- **Gameplay & API Parity**:
  - Fixed ammo unload refilling ammo boxes and `dropAllAmmo` returning every round; aligned server/client gun events, attachment cache updates, fire mode parsing, zoom index handling, burst first-round cancellation, and reload script error handling with Java 1.2.0.
  - Fixed external gun pack folder merging on load/reload so addon packs registered before creative catalog setup remain active.
- **Playback Replay**:
  - Fixed 20 FPS step stutter during held-gun walking/sprinting/ADS by aligning state sampling with Playback's post-`next_tick` delivery window and recording at tick boundaries.
  - Fixed first-person weapon view-turn sway failing to spring back after turning the camera during replay.

## [1.2.0-beta.1] - 2026-12-04

First public test build. The port of TaCZ 1.2.0 (Minecraft Java 1.20.1) is
feature-complete and playable end to end on Bedrock 1.26.60 / LeviLamina
26.60.12; a number of small visual and compatibility issues remain.

### Added

- Packaging: migrated from `tooth.json` to `lip.toml` (format 4) and switched
  the release archives to `mcmod` layout, so `lip install
  github.com/MRUIAW/TACZ-Bedrock` installs the complete mod (`tacz.dll`,
  `manifest.json`, `behavior_packs/`, `resource_packs/`, `gunpacks/`) into
  `mods/tacz/`.
- Packaging: the TaCZ default gun pack (`tacz_default_gun`: 70 guns, 128
  attachments, 25 ammo types) now ships in `gunpacks/`. Earlier builds only
  worked because the pack had been copied in by hand; a fresh install had no
  guns.
- Packaging: declared [UtilityRenderDistanceExpansion](https://github.com/MRUIAW/UtilityRenderDistanceExpansion)
  `>= 1.1.0 < 2.0.0` as a dependency for both the server and client packages.
- README rewritten for players and pack authors: features, requirements,
  installation, gun packs, versioning and credits.

### Changed

- Version scheme: releases now follow the ported TaCZ version
  (`1.2.0-beta.N` while testing, `1.2.0` when stable) instead of `0.4.x`.
- LeviLamina requirement is now the range `>= 26.60.12 < 26.61.0` for both
  packages; the client entry no longer depends on the removed `#client`
  variant.
- The build now copies `behavior_packs/` and `resource_packs/` into
  `bin/tacz/`, so a hand-installed build is complete.

## [0.4.182] - 2026-11-30

### Fixed
- **AmmoStorage Hybrid Duplicate Cursor Icon & Snap-Back (`packs/resource_packs/tacz_rp/ui/tacz_ammo_storage_screen.json`, `src-client/client/ui/AmmoStorageScreen.cpp`, `src-server/server/TaczBlocks.cpp`)**:
  - Moved custom top-half cell/bar/count overlay rendering into a `GradientRenderer::$render` (`MCAPI`) hook attached to `tacz_ammo_storage_top_overlay` (`layer: 10`), drawing strictly below vanilla's `flying_item_renderer` and `inventory_selected_icon`, and deleted the duplicate self-drawn cursor item icon.
  - Added `ItemStack::serverInitNetId()` (`MCAPI`) on `makeAmmoStack`, `handleAmmoStorageClick` cursor updates (with `hasSameUserData` diffing), `insertStackMainInvFirst`, `setPlayerSlot`, and `handleAmmoBoxSlotAction`, fixing Bedrock server-authoritative `ItemStackRequestActionHandler::_validateRequestSlot` rejections that caused withdrawn ammo to bounce back from inventory/drops.
- **Target Hit Sound `>= 16`-Block Cutoff (`packs/resource_packs/tacz_rp/sounds/sound_definitions.json`, `src/sound/SoundConcurrency.h`, `src-server/server/TaczBlocks.cpp`)**:
  - Updated `tacz.target_block_hit` to pure directional range (`min_distance: 10000`, `max_distance: 20000`) and computed per-player Java linear attenuation (`targetHitLinearGain`) with `mBypassListenerRangeCheck = true` in `broadcastTargetHitSound` (and `maxDist > 16.0f` in `broadcastSound`), restoring full audible range across `targetSoundDistance` (`0..256`) for both `tacz:target` and `tacz:target_minecart`.
- **Settings Menu Full Wiring Audit & Fixes (`src-client/client/ui/SettingsScreen.cpp`, `src/model/TaczConfig.cpp`, `src/gun/MeleeProtocol.h`, `src-client/client/gameplay/*`, `src-client/client/render/*`, `src-client/client/ui/*`, `src-server/server/*`, `src/pack/*`, `src/nbt/*`)**:
  - Fixed critical survival infinite-ammo bug when `creativePlayerConsumeAmmo = false` and offhand refill on respawn (`Shooter.cpp`, `GunItem.h/.cpp`).
  - Fixed `"Disabled"` optional keybind preservation (`meleeKey`, `interactKey`, `crawlKey`), unrestricted `melee_key` bindings (`G`/`R`/`H`), `melee_key`/`zoom_key` conflict exemption, and `debugMode` persistence across restarts.
  - Eliminated 4x server config write amplification and slider drag packet spam, added corrective read-only sync on non-OP rejection (`ServerProbe.cpp`), checked `!canSendToServer()` & `ShellExecuteW` status, fixed empty-handed crawl pitch clamping, `interactKeyDown` modifier leak, and `RefitScreen` thread dispatch.
  - Wired remaining live settings end-to-end: `destroy_glass` + `destroy_hardness`, `ignite_block`, `neutral_anger_dist` + `hostile_anger_dist`, `damage_counter_reset_time`, `target_render_distance` for `tacz:target_minecart`, `disable_tp_offhand_hotbar` on paperdolls, live `ocularInflate` cache rebuild under `cacheMutex`, `server_hitbox_offset` on explosions, `ammo_box_stack_size` client durability bar, `global_speed_modifier` on rangefinder, and damage/headshot/armor-ignore/weight multipliers + `refit_key` on Gun Tooltips and Refit Diagrams; hid 13 unimplemented/Java-only controls from UI (`71/71` remaining settings wired end-to-end).

## [0.4.181] - 2026-11-30

### Fixed
- **AmmoStorage Hybrid Open Race (`src-client/client/ui/AmmoStorageScreen.cpp`)**:
  - Armed `hybridPending` + `pendingHybridOpen` synchronously inside `AmmoStorageOpenHandler::handlePacket` instead of deferring to `ClientThreadExecutor`, fixing the race where `LegacyClientNetworkHandler::$handle(ContainerOpenPacket)` arrived before `hybridPending` and opened the player's vanilla inventory instead of `tacz_ammo_storage.tacz_ammo_storage_screen`.
  - Added `hydratePendingHybridOpenLocked`, flexible `inventory_screen` substring matching in `CreateAmmoStorageSceneHook`, `modal::sceneStack` top-scene matching, `hybridSeenOnTop` startup grace (`600ms`), and `-2` fallback guards on failed scene redirect.
- **Settings Screen Rewrite to Match Lamium (`src/model/SettingsLayout.h`, `src-client/client/ui/SettingsWidgets.*`, `src-client/client/ui/SettingsScreen.cpp`, `src-client/client/ui/ModalScene.*`)**:
  - Rebuilt UI visuals and widget primitives (`panel`, `toggleSwitch`, `slider`, `stepper`, 3D `keycaps`, `scrollbar`, `drawTipBox`, danger reset button) directly from Lamium `v0.9.0`'s palette (`0.063/0.067/0.075` @ `0.80` alpha, `#6CC349` green accent, `1.0f` crisp shadowed text, compact `14px` rows, `44px` wrapped 2-line footer, `全部`/`快捷键`/`枪包目录` sidebar).
  - Fixed all mouse/scroll/keyboard interaction bugs: added `UIScene::$render` active-view tracking in `ModalScene` (eliminating multi-view double renders), unified `displayedInverseScale / screenScale` input scaling, stopped cancelling `ActionMove`/`DataUp` and key-ups, added `PressOrder` drag/click ordering, scrollbar drag tracking, inline `NumberInput` typing/clamping, and `UIScene::$handleTextChar` + `KeyboardManager` UTF-8/IME support.

## [0.4.180] - 2026-11-30

### Fixed
- **AmmoStorage Hybrid Native Bottom Inventory & Cursor Desync (`src-server/server/TaczBlocks.cpp`, `src-client/client/ui/AmmoStorageScreen.cpp`)**:
  - Replaced `HudContainerManagerModel` / `ContainerType::Container` with `ServerPlayer::openInventory()` (`ContainerType::Inventory (-1)`) + `LegacyClientNetworkHandler::$handle(ContainerOpenPacket const&)` + `SceneFactory::createUIScene` redirecting `crafting.inventory_screen` / `crafting_pocket.inventory_screen_pocket` to `tacz_ammo_storage.tacz_ammo_storage_screen`, preventing early client container drops so native 36-slot drag-split and cursor hovered icons work natively.
  - Fixed session fallback tracking (`ammoStorageHybridFallbackPlayers`), sending `-2` fallback and closing stale server containers properly on fallback/distance/destroy/disconnect so custom `AmmoStorageScreen` fallback keeps its cursor in sync.
- **Java TaCZ 1.2.0 Full Sound Parity (`src/sound/SoundConcurrency.h`, `src/pack/GunDisplay.h`, `src/pack/GunPackParser.cpp`, `src-client/client/sound/GunSound.cpp`, `src-client/client/gameplay/ClientShooter.cpp`, `src-client/client/animation/GunAnimation.cpp`, `src-client/client/ui/GunHud.cpp`, `src-server/server/Shooter.cpp`, `src-server/server/BulletSystem.cpp`, `src-server/server/Melee.cpp`, `src-server/server/TaczBlocks.cpp`)**:
  - Switched local 1P gunshots (`shoot` / `silence` with Java quadratic `(vol)^2`) and local actions (`draw`, `put_away`, `reload_*`, `bolt`, `melee_*`, `fire_select`, `inspect*`, `dry_fire`, `flesh_hit`/`head_hit`/`kill`) to pure 2D playback via Bedrock `SoundSystemBase::playAt` with `"player"` category routing (bound to Bedrock's `Players` volume slider), removed non-Java zoom/melee-hit feedback sounds and `3p -> 1p` fallback, and handled `""`/`null` explicit sound muting in `GunDisplay` (e.g. `hk_mk23`, `spas_12` `fire_select`).
  - Kept remote players' 3P gunfire (`shoot_3p` / `silence_3p`) 3D directional via pure directional FMOD (`minDistance = 10000`, `maxDistance = 20000`) + explicit Java quadratic distance attenuation `(vol)^2 * (1 - dist / R)^2` + live head-position tracking (`Players` channel group), added server-side `enableGunSoundAnger` (`Mob::setTarget` on nearby untargeted monsters within `soundDist <= 64`), updated `targetSoundDistance` volume to `1.0f`, and aligned `BulletHolePacket` broadcast range with live config (`128` blocks).

### Added
- **Lamium-Style Standalone Settings Menu & Unified TaCZ 1.2.0 Config System (`src/model/TaczConfig.*`, `src/config/RuntimeConfig.*`, `src-client/client/ui/SettingsScreen.*`, `src/net/GunPackets.h`, `src-server/server/ServerProbe.cpp`)**:
  - Added `Alt+T` (rebindable) Lamium-style dark-slate modal Settings screen with live search, gunpack directory opener, per-tab reset, 7 categorized client & server tabs, inline Crosshair PNG previews, interactive sliders/steppers/toggles, live keybind recorder, hover tooltips, legacy config JSON migration (`aim/render/hud/crawl/workbench/server_config/preload.json`), immediate client persistence (`client_config.json`), and OP Server <-> Client live config sync (`ServerConfigSyncPacket` v2 & `ServerConfigUpdatePacket`).

## [0.4.179] - 2026-11-30

### Fixed
- **AmmoStorage Thread-Safety Crash (`src-client/client/ui/AmmoStorageScreen.cpp`, `src-server/server/TaczBlocks.cpp`)**:
  - Moved custom `AmmoStorageScreen` mouse-click/drag/shift-drag evaluation (`compatibleWithCursor`, `maxStackLimitFor`, `openedPlayer->getInventory()`) out of `MouseInputEvent` (Win32 input thread) into main-thread `processQueuedMouseEvents` inside `render()`, preventing Bedrock's `0xDEADC0DE` off-thread `ItemDescriptor` crash.
  - Added hybrid native container screen-name diagnostics (`CreateAmmoStorageSceneHook` matching both `"chest.small_chest_screen"` and `"small_chest_screen"` + server open / `-2` fallback logs).
- **Java-Style Tooltip Section Spacing, Prefix Matching & Scope Trait Lines (`src/model/TooltipStyle.h`, `src/pack/ItemTooltip.*`, `src-client/client/ui/GunHud.cpp`)**:
  - Tuned exact Java TaCZ 1.2.0 gaps: `CollapsedFooterGap = 3.f`, `ExpandedFooterGap = 6.f`, Gun first-section `+2px` (`4.f` desc / `6.f` non-desc) + icon `offsetY = 0.f`, AmmoBox (`6.f`, icon `offsetY = 1.f`, count `1.f`, usage `3.f`/`2.f`), and AmmoStorage (`4.f`/`7.f`, icon `offsetY = 1.f`, count `1.f`, more `3.f`).
  - Added `pack::matchTooltipPrefix` for `HoverTextRenderer::$render` so native inventory tooltips with normalized `§r`/trailing Bedrock or Lamium lines still hit `richTooltips` instead of falling back to unspaced native text.
  - Added missing Java scope/attachment trait lines (`+ Rangefinder`, `+ Fire Control`, thermal imaging vision modes, and `%ammo_count%` ammo counter) in `ItemTooltip.cpp`.

## [0.4.178] - 2026-11-30

### Fixed
- **XM157 Fire-Control Scope Distance Text in Deferred (`灵动视效`) & RTX (`src-client/client/render/GunRenderer.cpp`)**:
  - Removed `UVBias` (bit 2) from `buildColoredMesh(...)`, using `SupplementaryFieldAutoGenerationMode::NormalsAndTangents` (`1`) instead of `3` under `lighting != 0`. Neither `entity_alphatest` (RTX) nor `MeshFallbackForwardPBR` (Deferred without `isDrawingMovingBlock`) decodes `UVBias`, so `UVBias` had been shifting quad-minimum UVs by `+0.5` and halving quad-maximum UVs, compressing half the font atlas backwards into every glyph quad.

### Added
- **Java-Style Item Tooltip Section Spacing (`src/model/TooltipStyle.h`, `src/pack/ItemTooltip.*`, `src/nbt/PackItem.cpp`, `src-client/client/ui/GunHud.*`, `AmmoStorageScreen.cpp`, `GunSmithTableScreen.cpp`)**:
  - Added structured `RichTooltip` layouts (`TooltipLine` with per-line `gapBefore` and `indentX`, plus `TooltipIconEntry`) matching Java TaCZ 1.2.0 pixel gaps (`+2px` title/description, `+4px` gun/ammo-box/ammo-storage sections, `+5px`/`+8px` attachment collapsed & expanded sections, `+6px` pack block footer) with UTF-8 + `§` formatting-aware 300px word wrapping across both native inventory hover tooltips (`HoverTextRenderer::$render`) and custom screens (`AmmoStorageScreen`, `GunSmithTableScreen`, `RefitScreen`), replacing the 5-space icon indentation workaround.
- **Collab Painting (`blood_strike_1`) as a Vanilla Bedrock Painting (`src/model/CollabPainting.h`, `src-server/server/CollabPainting.*`, `src-client/client/render/CollabPainting.*`, `packs/resource_packs/tacz_rp/textures/painting/blood_strike_1.png`)**:
  - Registered non-public 2×2 split-mesh `Motif` `"blood_strike_1"` via `LeviLamina 26.60.10` `MCAPI` `Motif::Registry` hooks (`Motif::Registry::init`, `ItemStack::useOn`, `Painting::$placeHangingEntity`, `Painting::$dropItem`, and client `Painting::clientInitialize`), with `tacz:blood_strike_1` variant placement and localized item drop preservation.
- **AmmoStorage Hybrid Native Container UI Prototype (`packs/resource_packs/tacz_rp/ui/`, `src-server/server/TaczBlocks.cpp`, `src-client/client/ui/AmmoStorageScreen.cpp`)**:
  - Added zero-`MCNAPI` hybrid native container UI (`tacz_ammo_storage_screen.json` + server `HudContainerManagerModel` / `ContainerOpenPacket` / `PlayerUISlot::CursorSelected` sync + client `ChestContainerManagerModel::$isValid`, `LevelContainerManagerModel::$isValid`, `SceneFactory::createUIScene`, `ContainerScreenController::_handleAutoPlace` hooks) driving the 36 real player slots + native cursor natively while rendering/handling the 27 virtual bulk ammo cells + capacity header via overlay, with automatic watchdog fallback (`containerId = -2`) back to the custom `AmmoStorageScreen` if Bedrock closes the container early.

## [0.4.177] - 2026-11-30

### Fixed
- **`tacz:target_minecart` Emissive Red Bullseye in `arke`, Deferred (`灵动视效`), and Normal Mode (`packs/resource_packs/tacz_rp/`)**:
  - Generated `target_minecart_mers.png` (from Java TaCZ `target_minecart_s.png` via the LabPBR-to-MERS pipeline, preserving the 17 emissive red bullseye pixels + 1622 metallic pixels), preserved opaque `target_minecart_pbr.png`, added `target_minecart.texture_set.json`, and enabled `"capabilities": ["pbr"]` in `tacz_rp/manifest.json`.
  - Assigned `entity_emissive` to `center_illuminated` / `center2_illuminated` in `target_minecart.entity.json` & `target_minecart.render_controllers.json` with `alpha = 0` on those 17 red bullseye pixels in fallback `target_minecart.png`, so the red bullseye glows cleanly across normal mode, `arke`, and Deferred (`灵动视效`).

### Reverted
- **`tacz:target_minecart` Custom Elastic Collision Solver (`src/model/TaczBlocks.h`, `src-server/server/TaczBlocks.cpp`)**:
  - Reverted `0.4.176`'s custom pairwise collision solver back to pure vanilla Bedrock `push_mode: "legacy_minecart"` (`0.4.175`) so cart-vs-cart physics stay consistent with vanilla Bedrock minecarts.

## [0.4.176] - 2026-11-30

### Fixed
- **`tacz:target_minecart` Two-Cart Overlap on Rails (`src/model/TaczBlocks.h`, `src-server/server/TaczBlocks.cpp`, `tests/TaczBlocksTests.cpp`)**:
  - Added server-side pairwise 0.75-wide hard AABB collision solver (`resolveTargetMinecartPair` / `resolveTargetMinecartCollisions`) matching Java `TargetMinecart` + `AbstractMinecart.canCollideWith` behavior so two target minecarts bounce/separate cleanly on straight, curved, and sloped rails without entering each other or stuck dead-zones unless genuinely wall-crammed on both ends.
- **RTX (`lighting == 1`) Holographic Reticle Black Box (`src-client/client/render/GunRenderer.cpp`)**:
  - Cleanly reverted `rtxReticleBlendMat` / `rtxReticleBlendMaterial` (`switchable/entity_alphablend`) back to `entity_alphatest` (`material`), eliminating the opaque black square around the `sight_552` reticle under RTX (following user decision to drop further RTX-specific support).

### Notes
- **Rejoin Disconnect Error (`PacketPeers`)**: Verified in `LeviLamina.dll` / `LeviLamina.pdb` (`26.60.10`) that `PacketPeers::removeServer()` is only invoked in `ClientDisconnectHook` (`ClientNetworkHandler::$onDisconnect`) and failed `ClientStartGameHook` — not on voluntary world exit (`ClientInstance::$onLevelExit` / `_requestLeaveGameImpl`). Consequently `impl->registered` stays `true` until the first rejoin kick clears it, making the second rejoin succeed. Tracked as an upstream LeviLamina `26.60.10` client bug (fixable upstream in `ClientPacketPeers.cpp`).

## [0.4.175] - 2026-11-30

### Fixed
- **RTX (`lighting == 1`) 1P Optical Scopes, Red-Dot/Holo Sights & Residual BLAS Leaks (`src-client/client/render/GunRenderer.cpp`)**:
  - Added persistent zero-leak ADS pre-cut caches (`ensureRtxScopeStaticCache`, `ensureRtxGunAdsCutCache`) built once per scope / gun+scope combo so magnified scopes show sealed `Part::Ocular` rear caps in hipfire and cleanly punch through interior lenses (`lens_illuminated`), `scope_body` baffles, and gun rails/iron sights when ADS opens (`rtxMagnifiedOpen`).
  - Enabled non-illuminated black scope crosshairs alongside illuminated reticles (`Part::Division`), added glass-window containment checks (`clipInside` area ratio) for reflex/holo sights so reticles never float outside the lens in hipfire, and rendered RTX reticles with `switchable/entity_alphablend` (`rtxReticleBlendMaterial`) so transparent reticle texels no longer write solid depth in `DepthOnlyPass2`/`DepthOnlyPass3` and occlude muzzle smoke or tracers.
  - Guarded `drawMuzzle` CPU clipping and added persistent RTX static mesh caches for `textShows` / `impactPrediction` (`renderColoredVertices` never allocates stack `mce::Mesh` under RTX); raised `retiredDynamicMeshes` retention age to `2100` frames in RTX.
- **Deferred (`灵动视效`) Block Lighting & `/time` Lag (`src/model/LabPbrConverter.h`, `src-client/client/render/SkinnedPbrDraw.h`, `TaczBlockRenderer.cpp`, `WorkbenchRenderer.cpp`, `GunRenderer.cpp`)**:
  - Remapped LabPBR metalness (`G >= 231 -> 204`, `G == 230 -> 166`) instead of binary `255` so `(1.0 - metalness)` remains non-zero for real-time diffuse point/block/sky light in `DeferredShading` instead of relying 100% on temporally-crossfaded `s_SpecularIBLRecordsTexture` cubemaps (fixing abnormally dark night pegboards and `/time` brightness lag).
  - Switched world block renderers (`gun_pegboard`, `gun_display_case`, `workbench`, `target`, `statue`, `ammo_storage`, and mounted `ItemFramePlacement` items) from passing `blockLightColor = vec4(0)` to vanilla `BlockPos` + `LightVolumeManager` `ActorShaderManager::setupShaderParameters` (using `sampleBrightestNeighborPos` for opaque `ammo_storage`).
  - Split `SkinnedPbrDraw` `RenderMetadata` fallback into separate world vs item slots and forwarded per-block-actor `dragon::RenderMetadata` from `ItemFrameGunHook`.
- **`tacz:target_minecart` High-Speed Cart Collision & Derailed Yaw (`packs/behavior_packs/tacz_bp/entities/target_minecart.json`, `src-client/client/render/GunRenderer.cpp`)**:
  - Updated `target_minecart.json` to `"format_version": "1.26.30"` with vanilla `"minecraft:pushable_by_entity"` (`push_mode: "legacy_minecart"`) and `"minecraft:pushable_by_block": {}`, enabling momentum exchange & velocity damping (`mRequireCollisionOverlap = false`) so fast-approaching carts bounce apart cleanly instead of passing through.
  - Seeded `updateTargetMinecartClientState` base yaw from live `actor.getInterpolatedBodyRot(frameAlpha)` instead of stale `minecart.mRailRenderRot` so derailed target minecarts rotate smoothly when pushed.

## [0.4.174] - 2026-11-30

### Added
- **Deferred (`灵动视效`) Zero-`MCNAPI` LabPBR -> Bedrock MERS/Normal PBR Rendering (`src-client/client/render/SkinnedPbrDraw.h`, `GunRenderer.cpp`, `WorkbenchRenderer.cpp`, `TaczBlockRenderer.cpp`)**:
  - Routed world-lit gunpacks (guns, attachments, 3D ammo), custom workbenches, and built-in custom blocks (`target`, `statue`, `gun_pegboard`, `glow_gun_pegboard`, `gun_display_case`, `ammo_storage*`) through `MCAPI SkinnedMesh::draw` (`ActorPrepass` / `ActorForwardPBR`) when `lighting == 2` and converted `_s` / `_n` textures exist, uploading `NormalsAndTangents` and `boneId` streams alongside `ClientPBRTextureData` (`MERSTextureMode::Mers`, `NormalTextureMode::NormalMap`), with transparent fallback to `Mesh::renderMesh` prior to `RenderMetadata` capture or when assets lack PBR maps.

### Changed
- **LabPBR 1.3 Converter Enhancements (`src/model/LabPbrConverter.h`, `tests/LabPbrConverterTests.cpp`)**:
  - Added 3×3 Sobel heightmap normal synthesis from `_n.A` (including Whiteout normal blending when combined with `_n.RG`) so height-only LabPBR maps (e.g. `aa12_n.png`, `m249_n.png`, `scope_standard_8x_n.png`, and built-in block textures) generate tangent-space relief normals.
  - Mapped LabPBR emissive `0..254` to full-range `0..255` (`255 -> 0`) and renormalized out-of-circle `(nx, ny)` pairs.

### Fixed
- **RTX (`lighting == 1`) 1P Optical Scope Explosion (`src-client/client/render/GunRenderer.cpp`)**:
  - Disassembly of `Minecraft.Windows.exe` 1.26.60.05 confirmed that RTX `RenderMeshFallback` caches DXR BLAS by raw `mce::Mesh const*` for `2001` frames with a `32,768` global handle cap, causing per-frame `uploadWindowMesh` allocations (`25–43` uploads/frame) to poison recycled heap addresses in `retireDynamicMesh` (`1024`-entry cap).
  - Rendered scopes (`drawScope`) and gun bodies cleanly via persistent static `rigidMeshes` (`drawRigidGroup`) whenever `lighting == 1`, retired `windowMeshes` safely on attachment switch, and gated gun body CPU clipping off under RTX.

## [0.4.173] - 2026-11-30

### Fixed
- **`tacz:target_minecart` Cart-vs-Cart Collision & First-Frame Spawn Height (`packs/behavior_packs/tacz_bp/entities/target_minecart.json`, `src-server/server/TaczBlocks.cpp`)**:
  - Added `"minecraft:is_stackable": {}` (setting `ActorFlags::Stackable` so `MoveCollisionSystem::fetchStackableCollisionShapes` blocks cart-vs-cart pass-through just like vanilla minecarts) and removed dead `"minecraft:rail_physics": {}`.
  - Updated `spawnPos.y` from `by + 0.0625f + yOffset` to `by + 0.5f + yOffset` matching vanilla `MinecartItem::_useOn` and `RailMovementUtility::getPos` with `mHeightOffset = 0.35f`, eliminating the Frame-1 underground hitbox before Server Tick 1 sync.
- **Pegboard & DisplayCase East/West Selection Box Inversion (`src/model/TaczBlocks.h`, `src/block/WorkbenchBlock.cpp`)**:
  - Kept unmirrored `box3ToBedrockBox` for `minecraft:collision_box` and added X-mirrored `box3ToBedrockSelectionBox` (`origin.x = 8.0 - max.x * 16.0`) for `minecraft:selection_box`, matching Bedrock `BlockSelectionBoxDescription::initializeComponent`.
- **RTX 1P Scope Mesh Explosion (`src-client/client/render/GunRenderer.cpp`)**:
  - Switched `uploadWindowMesh` from `mce::PrimitiveMode::TriangleList` to `mce::PrimitiveMode::QuadList` (emitting valid quads and `{v0, v1, v2, v2}` degenerate quads for clipped triangles) because Bedrock RTX `RenderMeshFallback` ignores `mPrimitiveMode` on non-indexed meshes and binds `QuadIndexBuffer` in 4-vertex strides.
- **Deferred (`灵动视效`) Self-Lit World Blocks & Entities (`src-client/client/render/WorkbenchRenderer.cpp`, `TaczBlockRenderer.cpp`, `GunRenderer.cpp`, `AmmoEffects.cpp`, `BulletHoles.cpp`)**:
  - Passed `glm::vec4(0.f)` instead of `glm::vec4(1.f)` for `blockLightColor` in world-lit `ActorShaderManager::setupShaderParameters(..., BrightnessPair, ...)` calls so Deferred `MeshFallbackPrepass` evaluates `TileLightIntensity.x` rather than overriding block light with `(1, 1, 1)`.

## [0.4.172] - 2026-11-29

### Fixed
- **Target Minecart Slope/Curve Pitch & Offset in 1.26.60 World Renderer (`src-client/client/render/GunRenderer.cpp`)**:
  - Hooked `DataDrivenRendererV2::generateFrame` (`TargetMinecartRenderV2Hook`) alongside `DataDrivenRenderer::$render`, updating `mRailRenderRot`, `variable.rail_rotation`, and `variable.rail_offset_{x,y,z}` for every `tacz:target_minecart` in `mRequestedActors` per rendered frame.
  - Fixed the swapped `wx`/`wz` terms in the `(180 - yaw)` local rail offset transform (`offLocalX = wz * sn - wx * cs`, `offLocalZ = wx * sn + wz * cs`).
- **Gun Pegboard Right-Extension Orientation, East/West Collision Boxes, Instant Placement Tint & Lamium Tooltip Toggle (`src/model/TaczBlocks.h`, `src/block/WorkbenchBlock.h/.cpp`, `src-server/server/TaczBlocks.cpp`, `src-client/client/render/TaczBlockRenderer.cpp`, `src/model/HitboxDebug.h`, `src-client/client/render/HitboxDebug.cpp`)**:
  - Replaced stack-bound `targetSt.cardinal` `std::string_view` in `WorkbenchGetPlacementBlockHook` and `PlayerPlacingBlockEvent` with static-lifetime `computePegboardPlacementFacing(...)` matching Java `GunPegboardBlock.getStateForPlacement`, eliminating dangling `std::string_view` corruption during pegboard extension.
  - Removed the bogus X-mirror from `box3ToBedrockBox` (`b.min.x * 16 - 8`), aligning East/West selection and collision boxes with block geometry for pegboards and display cases.
  - Added client-side predicted RGB pegboard tint caching on placement (`registerPredictedPegboardColor` / `lookupPredictedPegboardColor`) until `DecoratedPotBlockActor` sherd data syncs, removing the single-frame undyed flash.
  - Required both `inspection.itemDetails` and `inspection.itemTooltip` in `parseLamiumSettingsJson`, and switched `pollLamiumLocked` from tick-modulus throttling to a `200ms` steady-clock interval.
- **RTX & Deferred Rendering of 1P/World Guns, Lasers & Custom Blocks (`src-client/client/render/GunRenderer.cpp`, `src/model/LaserBeam.h`, `src-client/client/render/TaczBlockRenderer.cpp`, `src-client/client/render/WorkbenchRenderer.cpp`)**:
  - Switched `"entity_alphatest"` / `"entity_alphablend"` lookups from `mce::RenderMaterialGroup::common()` to `switchable()`, validated `info->mPtr != nullptr` via `isMaterialResolved`, and extended `switchable()` usage to Deferred (`lighting == 2`) world blocks so RTX guns/blocks/drops render and Deferred blocks receive shading instead of appearing self-lit.
  - Re-enabled `usesAdditiveMaterial(1)` (`entity_beam_additive`) under RTX and cleared `screen.isDrawingFirstPersonObjects` around additive 1P laser draws in `LaserDraw::emit` so RTX 1P beams render in the additive overlay instead of dark/unlit BLAS.

## [0.4.171] - 2026-11-29

### Fixed
- **BDS Crash on Middle-Click Pick of `tacz:target_minecart` (`src-server/server/TaczBlocks.cpp`)**:
  - Adjusted `ServerNetworkHandler::$handle(ActorPickRequestPacket)` secondary-subobject pointer using `thisFor<NetEventCallback>()->_getServerPlayer(...)`, fixing the null/offset crash when middle-clicking a target minecart on a dedicated server.
- **AmmoBox Enchantment Glint 2D Whiteout & Missing 3D Hand Glint (`src-client/client/render/TaczBlockRenderer.cpp`)**:
  - Removed `model::packedRepeatUVQuads` calls on rotated glint quads (which threw `ModelError("packed repeat requires parser rectangular UVs")`, breaking 3D hand glint and throwing out of 2D enchanted AmmoBox icon rendering).
  - Replaced raw grayscale glint sampling under `One/One` additive blend with a cached seamless `4×4` pre-tiled `256×256` purple wave texture (`ensureGlintTileTextureLocked`) and strictly in-`[0.001, 0.999]` UV scroll mapping (`glintTileUV`), plus `try/catch` UI glint guards and full 1P/RTX 3D glint support.
- **`tacz:target_minecart` Vanilla Rail Alignment & Smooth Slope Transitions (`src-client/client/render/GunRenderer.cpp`)**:
  - Replaced the custom rail solver and competing 20 Hz tick update with direct calls to vanilla Bedrock's `MCAPI` `RailMovementUtility::getPos` and `RailMovementUtility::getPosOffs`, mirroring `DataDrivenRenderer_tempComponent_MinecartAdditionalRendering::preRender`'s `(180 - yaw)` local-offset transform matrix and reading `&actor->getDimensionBlockSource()` per rendered frame.

## [0.4.170] - 2026-11-29

### Fixed
- **Custom Block Mining Cracks in Vanilla & RTX (`src-client/client/render/TaczBlockRenderer.cpp`, `WorkbenchRenderer.cpp`)**:
  - Vanilla & Deferred: Switched crack overlay draws from `cracks_overlay_tile_entity.skinning` (which lacks `ALPHA_TEST` and turned Vanilla surfaces solid black under `Mesh::renderMesh` + `DST_COLOR, ZERO`) to `lrp->cracksOverlayAlphaTestMaterial` (`cracks_overlay_alpha_test`).
  - RTX: Switched crack overlay material to alpha-blended `entity_alphablend` with darkened vertex color `(0.18, 0.18, 0.18, 0.85)` and `+0.002` normal offset, preventing `DST_COLOR, ZERO` from zeroing base alpha inside `RasterizedObjects` RT and rendering cracks cleanly over ray-traced base blocks.
- **RTX Scope BLAS Corruption, Fullbright Blocks/Item-Frame/3P Guns & Black Arm Sleeves (`src-client/client/render/GunRenderer.cpp`, `TaczBlockRenderer.cpp`, `WorkbenchRenderer.cpp`, `PlayerArms.cpp`)**:
  - Replaced in-place `std::optional<mce::Mesh>` scope rebuilds with heap-allocated `std::unique_ptr<mce::Mesh>` + deferred retirement (`120` frames) and non-degenerate `TriangleList` uploads (`uploadWindowMesh`), and rendered untouched/static scope groups directly from cached `rigidMeshes`, eliminating `getOrCreateRTXMesh` pointer-keyed stale DXR BLAS collisions (`P4` & `P7`).
  - Selected `entity_alphatest` for non-1P custom blocks and Item-Frame / 3P / slung / dropped guns under RTX (`lighting == 1`) so geometry enters RTX BLAS lighting instead of falling back to unlit fullbright `RasterizedObjects` (`P5` & `P6`).
  - Switched 1P arm `sleeve` layer (`layer == 1`) under RTX to alpha-tested cutout (`matKind = 1`) instead of translucent `moving_block_blend` (`matKind = 2`), fixing solid-black transparent sleeve pixels (`P7`).
- **AmmoBox 2D & 3D Enchantment Glint (`src-client/client/render/TaczBlockRenderer.cpp`)**:
  - Replaced non-functional `ui_item_glint` / `mMatAlphaBlockGlint` multi-texture calls (dropped by `Mesh::_renderMesh` `FallbackMaterialTranslator`) with counter-scrolling slot-0 additive glint passes (`ui_texture_and_color_blur_additive` over greedy-merged opaque icon silhouette quads for 2D UI; `charged_creeper` over `+0.002 * normal` inflated mesh for 3D items).
- **1P Rapid-Fire 3D Gunfire Stuttering (`src-client/client/sound/GunSound.cpp`)**:
  - Switched `playMemory3D` to cache-first `sys->playAt` with disjoint `"tacz_3d/"` alias paths, avoiding main-thread full Vorbis re-decoding per shot; handled `UINT64_MAX` cache-miss return; bound FMOD `Channel*` once on spawn to eliminate per-frame FMOD channel-graph scans; and added `FMOD_Channel_Set3DSpread(180°)` + listener-distance-blended `FMOD_Channel_Set3DLevel` to remove 20 Hz stereo-3D panning jitter while preserving free-cam 3D attenuation.
- **`tacz:target_minecart` Geometry, Slopes, Placement & Middle-Click Pick (`target_minecart.geo.json`, `target_minecart.render_controllers.json`, `target_minecart.animation.json`, `GunRenderer.cpp`, `TaczBlocks.cpp`, `WorkbenchBlock.cpp`)**:
  - Parented `"target"` bone to `"root"` and hid player-skull overlay bones `"head"`/`"head2"` (`part_visibility`), removing the phantom top cube (`P1`) and keeping the target board aligned with sloped minecart tilt (`P2`/`P3`).
  - Ported Bedrock's 10-entry `EXITS` interpolated `getRailPos`/`getRailPosOffs` tangent + `73 * atan(vec.y)` smooth pitch & `variable.rail_offset_{x,y,z}` onto `updateTargetMinecartClientState`.
  - Fixed the `+0.35` double/triple spawn Y offset (`createSpawnedActor` with feet `spawnPos` & rail-aligned `initRot` prior to `addEntity`), aligned rail placement checks with vanilla `MinecartItem::$_useOn` (blocking occupied rails via 1×1×1 non-item `AABB` fetch, Adventure `canPlaceOn` & Spectator guards, 50ms same-block dedupe), and added `TargetMinecartPickActorHook` on `ServerNetworkHandler::$handle(ActorPickRequestPacket)` using `ServerPlayer::selectItem`.
- **Pegboard / AmmoBox Shapeless Dye Recipes (`src/block/TaczCraftingRecipes.cpp`)**:
  - Added `MCAPI` hooks on `ItemDescriptor::$ctor(ItemTag const&)` and `ItemRegistryRef::lookupByTag` so `registerDyeTags()` runs synchronously during `CraftingDataPacket::_read()` before `ItemDescriptor(ItemTag)` permanently leaves `mImpl == nullptr`; fixed per-slot dye count weighting and `ItemStack{base}` visual preview cloning, plus added recipe validity logging.

## [0.4.169] - 2026-11-29

### Changed
- **Upgraded SDK & Mod Dependency to LeviLamina `26.60.10` (`xmake.lua`, `tooth.json`, `packs/*/manifest.json`)**:
  - Updated build toolchain requirement, overlay package assertion, `tooth.json` dependencies, and pack manifests to version `0.4.169` / LeviLamina `26.60.10`.

### Fixed
- **1P/3P Moving Shooter 3D Gunfire Audio Tracking (`src-client/client/sound/GunSound.*`, `src-client/client/gameplay/ClientShooter.cpp`)**:
  - Dynamically tracks active 3D FMOD gunfire channels via `fmod.dll` C API and updates their 3D attributes to the shooter's live head position with zero Doppler each frame while preserving true `is3D = true` playback for Playback free-cam replay.
- **`tacz:target_minecart` Wobble, Spawn Spam, Offset, Hitbox & Initial Yaw (`packs/resource_packs/tacz_rp/...`, `src-server/server/BulletSystem.cpp`, `src-server/server/TaczBlocks.*`, `src/block/WorkbenchBlock.cpp`, `src-client/client/render/GunRenderer.*`, `src-client/client/sound/GunSound.cpp`)**:
  - Added server tick healing of `StructuralIntegrity` from `20` to `40` at `+1/tick` so gunshot wobble matches Java `sin(t) * t^2 / 10` (peak `6.33°`) instead of excessive bedrock deflection.
  - Prevented placement spam on rails via client `WorkbenchClientUseItemOnHook` interception and server 200ms cooldown with live held-slot validation/consumption.
  - Removed erroneous `+3.42 px` baked geo offset and extra `variable.tacz_y_offset`, synchronized `0.75 × 2.4` hitbox (`mHeightOffset = 0.35f`) symmetrically on server and client, and enabled `should_update_bones_and_effects_offscreen` + client `tickTargetMinecarts` with initial `mRailRenderRot` seeded from `actor.getRotation().y`.
- **AmmoBox 2D Icon & Lamium Batched Item Rendering (`packs/resource_packs/tacz_rp/textures/items/tacz_ammo_box.png`, `src-client/client/ui/GunHud.cpp`)**:
  - Replaced the unwrapped 3D UV sheet texture with a 64×64 isometric iron ammo box icon and extended `PackGuiItemChunk`/`PackGuiBatchEnd` to intercept `isCustomBlockItem` and `workbenchrender::isWorkbenchItem`.
- **AmmoBox Loaded Inner Ammo Icon (`src/pack/ItemTooltip.*`, `src/nbt/PackItem.cpp`, `src-client/client/ui/AmmoStorageScreen.cpp`, `tests/ItemTooltipTests.cpp`)**:
  - Added `buildAmmoBoxTooltip` + `AmmoIconMarker` + `rememberTooltip` and anchored `tooltipAmmoIconLines` to the first line before `\n` so trailing wrapped lines never suppress the icon.
- **AmmoBox Native Vanilla Enchantment Glint (`src-client/client/render/TaczBlockRenderer.cpp`, `src-client/client/ui/AmmoStorageScreen.cpp`)**:
  - Replaced 16-frame synthetic CPU alpha-blend textures with native Bedrock `ui_item_glint` (2D UI) and `mMatAlphaBlockGlint` / `entity_alphatest_glint` (3D single-pass) driven by `ItemInHandRenderer::mGlintTexture`, `ActorShaderManager::setupShaderParameters`, and `Mesh::renderMesh(gsl::span)`, and fixed `AmmoStorageScreen` `foil` ordering.
- **GunDisplayCase Flying Shift+RightClick (`src/block/WorkbenchBlock.*`, `src-server/server/TaczBlocks.cpp`, `src-client/client/gameplay/ClientShooter.cpp`, `src-client/client/render/TaczBlockRenderer.cpp`)**:
  - Added unified `isShiftInputHeld(Actor const&)` reading ECS movement input components (`MoveInputComponent`, `RawMoveInputComponent`, `ServerPlayerCurrentMovementComponent`) so Shift+RightClick and Shift+Space+RightClick open/close display cases while flying.
- **GunPegboard Dyeing (`src/block/TaczCraftingRecipes.*`, `src/block/WorkbenchBlock.cpp`)**:
  - Moved `RecipesInitHook`/`RecipesClearHook`/`ClientAddItemRecipeHook` into `load()` so BDS `Recipes::init` is captured before `enable()`, removed `#ifdef TACZ_CLIENT` around `registerDyeTags()`, replaced raw-pointer registry caching with live `"tacz:dye"` tag verification, preserved multi-dye `mCount`, added server post-craft NBT inventory resync, and stopped pegboard right-click from swallowing non-displayable items.
- **GunPegboard & GunDisplayCase Left-Click Weapon Removal (`src/net/AmmoStoragePackets.h`, `src/net/PacketContract.cpp`, `src/block/WorkbenchBlock.cpp`, `src-server/server/TaczBlocks.cpp`)**:
  - Added C2S `DisplaySlotRemovePacket` dispatched from `tryHandleSlotStartDestroy` (with 200ms debounce and 250ms post-removal hold-break guard) for both Survival retrieval and Creative removal.

## [0.4.168] - 2026-11-28

### Added
- **True 3D Positioned Gunfire Audio & Multiplayer `shoot_3p`/`silence_3p` Broadcast (`src/sound/SoundConcurrency.h`, `src/gun/AttachmentEffects.h`, `src/pack/AttachmentEffects.h`, `src/net/GunPackets.h`, `src-client/client/sound/GunSound.*`, `src-client/client/gameplay/ClientShooter.cpp`, `src-server/server/Shooter.cpp`)**:
  - Routed first-person and remote gunfire (`shoot`/`silence`/`shoot_3p`/`silence_3p`) through `SoundSystemBase::loadFromMemory` + `SoundSystemBase::playAt` with `is3D = true`, world head coordinates, and Java-parity sound distances (`64` default, `16` silenced, `fire_multiplier`/`silence_multiplier`, and `SilenceModifier` distance evaluation), while keeping local handling/UI/animation sounds 2D relative.
  - Added `ServerSoundPacket` so the server broadcasts 3P gunfire sounds to nearby players on each shot, isolated sound alias pools per `SoundKey{owner, soundId}` so local and remote shooters never collide, and added client-side `remoteInbox` draining on the frame thread with live entity head tracking.
- **Multiplayer `StartTracking` Sync & Remote Third-Person ADS (`src/gun/SyncedShooterData.h`, `src/net/GunPackets.h`, `src-server/server/Shooter.cpp`, `src-client/client/gameplay/ClientShooter.*`, `src-client/client/render/ThirdPersonPose.cpp`)**:
  - Added `RequestShooterSyncPacket` + server/client `StartTracking` catch-up so joining, respawning, or entering tracking range receives full shooter snapshots (`SyncedShooterDataPacket`) and drives remote third-person aiming pose (`syncedAimingProgress(runtimeId)`).
- **Bullet Hole 3-Backend Emissive Birth Glow (`src-client/client/render/BulletHoles.cpp`)**:
  - Added a dedicated 15-level cooling emissive glow quad alongside the `SingleBlock` bullet-hole base scorch: additive `charged_creeper` for Vanilla & Deferred/Arke (eliminating dark-room dimming and grey IBL halos) and 1×1 `mBedrockMERSTextureData` emissive progression (`254 -> 0`) under RTX.

### Fixed
- **Win32 SEH & Build Safety (`src-client/client/render/SkinBindingMemory.h`, `SkinBindingSnapshot.h`, `xmake.lua`)**:
  - Replaced C++ `std::shared_ptr` assignment/`memset` and `Json::Value::empty()/size()` inside `__try` with pure-POD SEH leaves (`InterlockedCompareExchange` CAS on `_Ref_count_base::_Uses` and POD `VectorHeader`/`MapHeader` reads), removed dead `retainTexture`, eliminated `-Wnontrivial-memcall`, and unified `xmake.lua` flags cleanly to `/EHs` without `/EHa`.
- **Typed `OptionID::CameraShake` (`src-client/client/render/CameraBones.cpp`)**:
  - Replaced hardcoded `static_cast<OptionID>(0x23a)` with `OptionID::CameraShake` while keeping `mSaveTag == "camera_shake"` verification.
- **Symmetric `TaczMod::unload()` Lifecycle (`src/mod/TaczMod.*`)**:
  - Added `TaczMod::unload()` (auto-bound by `LL_REGISTER_MOD`) to symmetrically tear down `load()`-stage hooks (`disableSkinTextureSource`, `client::refit`, `client::hud`, `block::workbench`, `server::creative`, `server::probe`, Lua modifier callbacks) even if `enable()`/`disable()` never ran.
- **Clean Compiler Warnings & Project Metadata (`src-client/client/ui/GunHud.cpp`, `README.md`)**:
  - Suppressed `-Wcast-function-type-mismatch` specifically around `PackFlyingIcon` (`FlyingItemRenderer::_renderGuiIcon` 7-arg live ABI vs 8-arg SDK header) and updated `README.md` from LeviLamina template text to `TaCZ-Bedrock`.

## [0.4.167] - 2026-11-28
- 修复所有工作台、石像、标靶模型不显示，以及挂板、枪械展示柜、弹药库变成纯黑的问题：修正 `WorkbenchRenderer`、`TaczBlockRenderer` 与 `ItemFrameGunHook` 对正常渲染通道误判 `breakingAmount == 0` 为破坏通道，并重构 `buildCrackVertices` 生成严格矩形对齐的 UV 以通过 `packedRepeatUVQuads`
- 修复第一人称手持自定义物品切换动画启用后模型方向与位置错误的问题：`ThirdPersonGunHook` 改为在原版第一人称矩阵上仅叠加 `mHandAnimationState[Mainhand]` 下沉与 `Mob::mSwingTime`/`mAttackAnim` 挥动变换，保留原始物品朝向与摆放位姿
- 修复 `tacz:target_minecart` 在铁轨上及脱轨后下陷地面的问题：恢复 `target_minecart.json` 原版 `0.98 x 0.7` 碰撞箱、移除客户端/服务端失步的 `OffsetsComponent` 修改、以 `variable.tacz_y_offset` 补偿模型坐标、修正 `math.sin(variable.hurt * 57.29578)` 角度换算，并维持子弹与 XM157 的 Java `0.75 x 2.4` 命中判定
- 优化弹药库 UI 交互：移除格子点击音效、修复手持物品双击聚合失效、完善满格拒绝与拖拽均分实时预览、新增 Shift+拖拽扫掠快捷存取、为玩家槽与光标添加附魔光效及原版耐久度条，并补充服务端手持弹药盒右键存取一致逻辑
- 更正 `docs/ROADMAP.md` 阶段 7 状态：将光学瞄具（含部分尚未实现特效）、其余 TaCZ 方块及其余 TaCZ 物品调整回 `🟡`

## [0.4.166] - 2026-11-28

### Fixed
- **Shapeless Dye Recipes & Crafting NBT Transfer (`src/block/TaczCraftingRecipes.*`, `src/block/WorkbenchBlock.cpp`, 24 `*_dye_{1..8}.json`)**:
  - Dynamically registered `"tacz:dye"` on the 16 standard dye items (`minecraft:white_dye`..`minecraft:black_dye`) via `MCAPI` `ItemRegistryRef::allowTagUpdate`/`Item::addTag`/`addItemToTagMap` (`Recipes::init` + client block hooks) and updated all 24 pegboard/ammo-box shapeless dye recipes from `"minecraft:dye"` to `"tacz:dye"`.
  - Fixed `CreatedOutputContainer` slot index from `0` to `50` (`0x32`) and added `ItemStackRequestActionHandler::_handleTransfer` / `_handleRemove` hooks (`MCAPI`) so both manual and Recipe Book (`CraftRecipeAuto`) crafting retain `TaczAmmoStorage`, `TaczPegboardColor`, and `TaczAmmoBoxColor` NBT.
- **Gun Display Case Placement & Pick-Block (`src/block/WorkbenchBlock.cpp`, `src-server/server/Workbench.cpp`, `src-server/server/TaczBlocks.cpp`)**:
  - Removed premature `region.setBlock` in `PlayerPlacedBlockEvent` so connected placement plays vanilla place sound, consumes survival items, and plays swing animation; added `(held.isNull() || !held.mBlock)` sneak guard in `WorkbenchBlockUseHook`.
  - Normalized Molang boolean state checks (`q.block_state('tacz:locked')` / `!q.block_state('tacz:locked')`), preferred `tacz_bp` in `injectJson`, and aligned fallback `locked = true`.
- **Ammo Storage UI, Multi-Icon Tooltips, Pick-Block, Particles & Creative Drops (`src-client/client/ui/AmmoStorageScreen.cpp`, `src-client/client/ui/GunHud.*`, `src/pack/ItemTooltip.*`, `src/nbt/PackItem.cpp`, `src/block/WorkbenchBlock.cpp`, `src-server/server/TaczBlocks.cpp`)**:
  - Fixed `cell_image` 9-slice UV cuts (`0.2` / `0.8`, 1px border), kept `TexturePtr` alive past `flushImages`, restored Mojangles default font and `0.4` backdrop alpha while preserving strict Java UI layout.
  - Added multi-icon AmmoStorage tooltips (up to 5 bullet icons + 2-line gold/gray layout) and removed trailing `"§r"` resetting `(+DATA)` lore styling.
  - Gated `WorkbenchAsItemInstanceHook` NBT copy on `withData` and stripped raw `DecoratedPot` tags on Ctrl+middle-click; switched all 3 tiers to `iron_block` break particles via `BlockGraphics` + `BlockGraphics::reloadBlockTextures` hook; removed creative filled-block drop.
- **Ammo Box Icons, Glint, `"AmmoId"` Collision & Creative Deduplication (`src/nbt/{PackItem,AmmoItem}.cpp`, `src-server/server/CreativeCatalog.cpp`, `src-client/client/ui/GunHud.cpp`, `src-client/client/render/TaczBlockRenderer.cpp`)**:
  - Excluded `tacz:ammo_box` from `readItemIdentity` and `readAmmoId` so loaded ammo boxes retain their box name/model and are not consumed as single rounds.
  - Cached full-NBT `ItemStack`s for custom block slots in `GunHud.cpp` (fixing 2D tier icons, 2D creative glint, 2D fill bar, and dyed pegboards), added 3D creative glint overlay in `TaczBlockRenderer.cpp`, and removed duplicate `BuiltinBoxes` injection in `TACZ | 弹药`.
- **Target Minecart (`packs/{behavior,resource}_packs/...`, `src-server/server/{TaczBlocks,BulletSystem}.cpp`, `src-client/client/render/GunRenderer.cpp`)**:
  - Added 2000ms sliding-window accumulated bullet damage readout, Java survival multi-punch wobble/durability vs instant creative break, `mHeightOffset = 0.35f` on rails (no sinking), rail tangent yaw (`mRailRenderRot`) & slope pitch, `root` bone hierarchy + wobble animation JSON, and corrected `StructuralIntegrity` (`30`) wobble amplitude.
- **HUD, XM157, Hotbar Switch Animation & Block Mining Cracks (`GunHud.cpp`, `GunRenderer.cpp`, `TaczBlockRenderer.*`, `WorkbenchRenderer.*`, `TextShow.cpp`)**:
  - Added scaled manual shadows (`0.5f * scale`) for `unicodeFont` Heat Bar / KillAmount / HudToast labels; reset `currentShaderColor` to `{1,1,1,1}` and trimmed corner overlap on XM157 additive prediction box; delegated non-gun hotbar switch/bob/swing & post-gun pull-out to native `renderFirstPerson` while intercepting main-hand custom draws; and rendered world-proportional-UV `destroy_stage_0..9` crack overlays across all custom blocks including 2-block partners.

## [0.4.165] - 2026-11-28

### Added
- **`tacz:ammo_box` (Iron / Gold / Diamond / Creative / All-Type Creative) (`src/model/AmmoBox.h`, `src/nbt/AmmoBoxItem.*`, `src/nbt/AmmoItem.cpp`, `src/nbt/PackItem.cpp`, `src/block/TaczCraftingRecipes.*`, `src-client/client/gameplay/AmmoBoxContainerHook.cpp`, `src-client/client/render/TaczBlockRenderer.cpp`)**:
  - Added 3/6/9-stack iron/gold/diamond ammo boxes plus single-type and all-type creative boxes with Java 9-model & texture parity (open/closed lid state, dynamic fill bar, 16-frame creative glint, and CPU dye tinting + LabPBR maps).
  - Integrated ammo box reload/extract scanning (`countAmmo`/`extractAmmo`), crafting-table level upgrades and dye mixing, cauldron dye washing, inventory/chest/crafting/furnace right-click deposit/withdraw (`AmmoBoxSlotActionPacket` across `ContainerScreenController`, `CraftingScreenController`, `FurnaceScreenController`), Ammo Storage world refill/unload, `TACZ | Ammo` creative entries, and localized hover tooltips.
- **`tacz:target_minecart` (Target Minecart / 标靶车) (`packs/behavior_packs/tacz_bp/{entities,items}/target_minecart.json`, `packs/resource_packs/tacz_rp/{entity,render_controllers,models/entity,textures}/target_minecart*`, `src-server/server/TaczBlocks.cpp`, `src-server/server/BulletSystem.cpp`)**:
  - Added pure BP/RP + `MCAPI` entity/item implementation (zero `MCNAPI`), crafting recipe, `TACZ | Blocks` creative entry, rail placement & break/drop preserving anvil custom names, chest/head bullseye multiplier (`2.0x`), tick-based wobble decay, and range-checked hit sound + localized HUD toast readout.
- **Kill Streak Counter (`KillAmountOverlay`) & HUD Toast System (`HudToastPacket`, `src/model/KillAmount.h`, `src-client/client/ui/GunHud.*`)**:
  - Added Java-parity `☠ x NN` kill-streak badge driven by `HitFeedbackPacket` kill confirmations, and replaced all 5 client/server ActionBar calls with an independent fade-out `HudToastOverlay`.
- **Vanilla Hopper Support & Hopper Protection (`src-server/server/TaczBlocks.cpp`)**:
  - Added `Hopper::_pushOutItems` and `Hopper::_tryPullInItemsFromAboveContainer` (`MCAPI`) hooks supporting 6-face hopper insertion and bottom-face extraction for `tacz:ammo_storage*`, while preventing vanilla hoppers from mis-interacting with other TaCZ custom `DecoratedPot` blocks.

### Changed
- **Ammo Storage Container UI & Container Behavior (`src/net/AmmoStoragePackets.h`, `src-client/client/ui/AmmoStorageScreen.cpp`, `src-server/server/TaczBlocks.cpp`)**:
  - Rebuilt `AmmoStorageScreen` with vanilla nine-slice container frames, dynamic rows, hover highlights, cursor-carried stack rendering, drag-split, double-click gather, shift quick-move, hotbar swap (`1`–`9`), `Q`/`Ctrl+Q` drop, ceiling half-stack handling, live multi-viewer broadcast sync, and crafting-table gold/diamond upgrade NBT preservation (`TaczAmmoStorage`).
- **Overheat Bar Font & Cooldown Tremble (`src/model/HeatHud.h`, `src-client/client/ui/GunHud.cpp`)**:
  - Switched overheat readout text to `unicodeFont`, added `0.1f` overheat frame tint floor, and replicated Java integer-truncated cooldown tremble on the heat bar center position.
- **Crafting-Only Pegboard Dyeing & Color Hex Gating (`src/block/TaczCraftingRecipes.*`, `src/pack/ItemTooltip.*`, `src/nbt/PackItem.cpp`, `src-client/client/render/HitboxDebug.*`)**:
  - Removed placed-pegboard right-click dyeing in favor of crafting-table dye mixing recipes matching Java, and gated `#XXXXXX` hex tooltips behind Lamium `"物品详情"` (`inspection.itemDetails`).

### Fixed
- **Gun Pegboard Wireframe & Tinted Shading (`src-client/client/render/TaczBlockRenderer.cpp`)**:
  - Switched pegboard slot/corner selection wireframes to `RenderlayerBlend` with `+0.004f` outward normal offset and `isPegboardSlotActive` occlusion gating; replaced runtime shader color modulation with CPU-tinted texture variants that preserve LabPBR `_n` / `_mer` maps.
- **Gun Display Case Box Mirroring, Placement Sync & Lock Hints (`src/model/TaczBlocks.h`, `src/block/WorkbenchBlock.cpp`, `src-server/server/TaczBlocks.cpp`, `src-client/client/gameplay/ClientShooter.cpp`)**:
  - Fixed East/West `box3ToJson` X-mirror formula (`origin.x = 8.0 - b.max.x * 16.0`), added synchronous `BlockType::$getPlacementBlock` placement & `BlockChangedEvent` neighbor orientation sync, localized lock/unlock key hints via `RemappingLayout` + keyboard `key.use`, and allowed placing guns on unlocked display cases even while aiming/holding items.
- **Ammo Storage Brightness (`src-client/client/render/TaczBlockRenderer.cpp`)**:
  - Sampled max brightness across all 6 adjacent air/non-occluding blocks so `tacz:ammo_storage*` no longer renders black in Vanilla lighting.

## [0.4.164] - 2026-11-28

### Fixed
- **Client Join Crash (`MCFOLD` `BlockType::$hasComparatorSignal` ICF Collision) (`src/block/WorkbenchBlock.cpp`)**:
  - Removed `BlockTypeHasComparatorSignalHook` and `BlockTypeGetComparatorSignalHook` (`MCFOLD`), because MSVC ICF folded `&BlockType::$hasComparatorSignal` together with `&BlockType::$isSlabBlock` (`vtable[29]`), causing `tacz:ammo_storage*` to be treated as `SlabBlock*` during `StartGamePacket` `BlockItem` creation and crash (`0xC0000005` in `SlabBlockItem`).
  - Replaced with `AmmoStorageCircuitEvaluateHook` on `CircuitSystem::evaluate` (`MCAPI`), driving `ComparatorCapacitor::mRearAnalogStrength` (`0..15`) and `mHasAnalogBeenSet` directly for comparators reading `tacz:ammo_storage*` blocks (or through 1 opaque solid block).

## [0.4.163] - 2026-11-27

### Added
- **Remaining 6 TaCZ Blocks (`src/model/JavaBlockModel.h`, `src/model/AmmoStorage.h`, `src/net/AmmoStoragePackets.h`, `src/block/WorkbenchBlock.*`, `src-server/server/TaczBlocks.*`, `src-server/server/ServerProbe.cpp`, `src-client/client/render/TaczBlockRenderer.*`, `src-client/client/ui/AmmoStorageScreen.*`)**:
  - **`tacz:gun_pegboard` & `tacz:glow_gun_pegboard`**: Wall/floor 4×4 (32 corner-slot) gun/attachment/ammo display boards with Java `straight`/`corner_left`/`corner_right` auto-connection, item ejection on shape changes, crafting & in-world dye mixing (`minecraft:*_dye`), adjacent color inheritance, cauldron washing, pick-block color copy, left-click single-slot pop-off (`startDestroyBlock` hook), fullbright LED strips & fullbright mounted items on `glow_gun_pegboard`, slot red/yellow highlight wireframes + L-corner outline (`LevelRendererPlayer::renderHitSelect`), 0.65-alpha ghost placement preview, and live `/tacz debug pegboard <count> <same|different> [<pos>]` stress placement.
  - **`tacz:gun_display_case`**: 16-slot secure glass-front display case with 1200 explosion resistance, multipart connected rim & glass panes, sneak-place isolation, BFS connected lock-group toggling up to 512 blocks (`Shift + Right Click`), hollow U-frame unlocked collision box vs back-panel raycast outline, fullbright item rendering, 0.65-alpha preview, slot highlights when unlocked, and `DisplayCaseLockHintOverlay` prompt in `GunHud`.
  - **`tacz:ammo_storage`, `tacz:ammo_storage_gold`, `tacz:ammo_storage_diamond`**: 216 / 432 / 864-stack portable bulk ammo storages (27 distinct ammo+NBT variants) with block entity persistence + portable `TaczAmmoStorage` break/place/upgrade (`minecraft:gold_ingot` / `minecraft:diamond` recipes & sneak-right-click in world), 0–15 redstone comparator output (`hasComparatorSignal`/`getComparatorSignal`), ammo box refill/unload, holding-gun `[O]` quick 1-stack pickup with 20-tick actionbar accumulation (`AmmoStorageInteractPacket`), rich hover tooltips (`ItemTooltip` / `PackItem`), and `176×194` `AmmoStorageScreen` container UI (`AmmoStorageOpenPacket` / `AmmoStorageContentsPacket` / `AmmoStorageClickPacket`).
- **HUD Paperdoll Clipping Diagnostic Document (`docs/HUD-PAPERDOLL-CLIPPING.md`)**: Detailed root-cause write-up (`proj[2][2]=-0.002`, `HudPlayerRenderer` `15×` isotropic scale vs `LivePlayerRenderer`, LeviLamina `26.60.9` `MCAPI` hook declarations, and `-Z` translation fix guidance for external mod authors) plus `docs/TACZ-BLOCKS-HOOKS-0.4.163.md`.
- **Separate `tacz_blocks` Creative Group (`src/pack/CreativeCatalog.h`, `src-server/server/CreativeCatalog.cpp`, 16 `.lang` files)**: Moved `tacz:target`, `tacz:statue`, and the 6 new blocks into their own `TACZ | 装饰与功能方块` (`itemGroup.name.tacz_blocks`) creative tab group outside `TACZ | 工作台`.

### Fixed
- **Target Vertical Stacking & True T-Shape Ray/Outline**: Removed `belowDeco` vertical-stacking ban on `tacz:target`/`tacz:statue` (keeping occupied-cell overlap prevention), added `Block::clip` hook (`tacz:target` lower stand no longer stops crosshairs or bullets on empty bottom corners), and added `LevelRendererPlayer::renderHitSelect` T-shape outline rendering.
- **Interact Key Subtitle `§k` Garbage (`src-client/client/ui/GunHud.cpp`)**: Fixed dangling `std::string_view` passed to `MinecraftUIRenderContext::drawText` before `flushText` in `drawCentered` by transferring string ownership (`std::string&&`).
- **Interact Key Whitelist**: Added `tacz:ammo_storage_gold` and `tacz:ammo_storage_diamond` directly to `DefaultInteractBlockIds` (`src/gun/InteractKey.h`) and added the gray `ammo_storage_pickup` subtitle to `GunHud`.

## [0.4.162] - 2026-11-27

### Added
- **Java-Parity Interact Key (`O`) + Crosshair Prompt (`src/gun/InteractKey.h`, `src-client/client/gameplay/ClientInputHandoff.*`, `ClientAim.cpp`, `ClientShooter.*`, `GunHud.cpp`)**:
  - Added configurable `interactKey` (default `"O"`) and `disableInteractHudText` plus whitelist/blacklist overrides in `config/aim.json`.
  - Holding a gun and pressing `O` emits a synthetic vanilla right-click past `ClientShooter`'s right-click ADS gate to interact with whitelisted blocks (`tacz:statue`, TaCZ workbenches, chests, doors, trapdoors, buttons, levers, shulker boxes, item frames, etc.) and entities (`villager`, `villager_v2`, `wandering_trader`, `horse`, `mule`, `camel`, `boat`, `chest_boat`, `minecart`, `chest_minecart`, item frames).
  - Updated gun-held mouse right-click exemption to Java `ClientPreventGunClick` parity (only native item frames exempt; `tacz:statue` and workbenches use the Interact Key while holding a gun), and added Java yellow/gray HUD prompt overlay (`gui.tacz.interact_key.text.desc` / `.gun_smith_table_filter`) above the crosshair.

### Fixed
- **Hit-Surface Smoke Scale & Block Debris Spawning (`src/model/HitSurfaceParticles.h`, `src-client/client/render/AmmoEffects.cpp`)**:
  - Updated `resolveCloudSize` to Java `PlayerCloudParticle` (`2.5x`, `[0.25, 0.50]` base) vs `Smoke` (`[0.10, 0.20]`) scale.
  - Fixed `spawnTerrainHitParticles` aborting on iteration 0 (`blockSpawned=0`) when `addTerrainParticleEffect` didn't increment `AmmoInitialize`'s `req.consumed`: tries legacy `ParticleType::Terrain` first and otherwise iterates all `blockCount` debris specs cleanly.
- **Workbench Misc Tab Icon Visibility (`src-client/client/ui/GunSmithTableScreen.cpp`)**:
  - Kept custom TaCZ flat-quad icons (`WorkbenchRenderer::drawGuiQuad`, `TaczBlockRenderer::drawGuiQuad`, `PackGuiItem` direct quads) at `worldBefore` (`z = 0`) while keeping the `+150.f` depth offset strictly on vanilla native `ItemRenderer::renderGuiItemNew` items, restoring the Misc tab's `tacz:gun_smith_table` icon without re-introducing 3D block clipping.
- **`tacz:target` & `tacz:statue` Multi-Block Permutations, Boxes & Target Bullseye (`src/block/WorkbenchBlock.cpp`, `src-server/server/TaczBlocks.cpp`, `src/model/GeoModel.cpp`, `src-client/client/render/TaczBlockRenderer.cpp`)**:
  - Replaced `Block::tryGetFromRegistry(HashedString, BlockStatesType)` lookup with direct `forEachBlockPermutation` matching on `tacz:target` and `tacz:statue` so `part=1` and `stand=true` resolve deterministically without `stand=false` turning off the upper block's `selection_box`/`collision_box`.
  - Added `1.21.130` multi-box T-shaped `minecraft:collision_box` for `tacz:target` lower stand (with clean `1.21.120`/`1.21.80` fallback) and tightened client/server placement checks against stacking `tacz:target`/`tacz:statue` onto/above existing decoration blocks.
  - Fixed `TaczBlockRenderer::isBoneUnder` to walk `bone.parent` on unnamed rotated-cube helper bones and propagated `illuminated` to helper children in `GeoModel.cpp`, restoring `tacz:target` bevels, bolt, and full-bright red bullseye (`center_illuminated`).

## [0.4.161] - 2026-11-27

### Added
- Implemented Milestone 2 Batch 1 custom blocks using pure-C++ registration (`src/block/WorkbenchBlock.*`, `src/model/TaczBlocks.h`, `src-server/server/TaczBlocks.*`, `src-client/client/render/TaczBlockRenderer.*`) with crafting recipes, creative catalog entries, LabPBR textures (`_n`/`_s`), extruded 2D held/dropped/frame item meshes, and GUI icons:
  - **`tacz:target` (Humanoid Target / 人形标靶)**: 1×2 vertical multi-block, Java-matched collision/selection boxes (stand & knocked-down), front-face bullet hit detection with bullseye 1–15 redstone strength (`minecraft:redstone_producer` + 5-second/100-tick auto-reset), smooth `+45°`/`-18°` per-tick `target_upper` hinge animation, actionbar damage/distance readout (`message.tacz.target_minecart.hit`), `tacz.target_block_hit` sound broadcast, anvil custom name preservation, and bullet-hole suppression.
  - **`tacz:statue` (Stone Statue / 石像)**: 1×2 vertical multi-block, right-click with any gun to mount/swap (shrinking 1 in survival) or empty-hand / break to drop, client 3D floating/bobbing full-bright gun display synced across clients, and periodic `END_ROD` particles every 100 ticks.

### Fixed
- Fixed bullet block-hit `minecraft:cloud` / `smoke` / `large_smoke` / `white_smoke` / `dust_plume` particles rendering pure white regardless of gunpack hex color by introducing a Molang-tinted Snowstorm effect (`tacz:hit_surface_cloud`), and added per-tick deduplicated block-hit step sounds matching Java `HitBlockEffectHandler`.
- Fixed Gun Smith Table (`GunSmithTableScreen`) material list item icons disappearing in `0.4.160` by correcting the `worldMatrixStack` `depthOffset` sign under `proj22 = -0.002` (`+150.f`), preserving visibility while preventing near-plane corner clipping on 3D block icons.

## [0.4.160] - 2026-11-27

### Added
- Implemented Java TaCZ 1.2.0 `HitBlockEffectHandler` / `HitSurfaceParticleSpawner` bullet block-hit particles (`src/model/HitSurfaceParticles.h`, `src/pack/HoleAssets.cpp`, `src-client/client/render/AmmoEffects.cpp`, `src-client/client/render/BulletHoles.cpp`):
  - Propagated `incendiary` (`b.igniteEntity`) through `model::hole::Message` without changing v1 byte layout when false.
  - Spawns block-breaking terrain debris (`hit_block_particle_count`, default 3, max 32) or `ParticleType::Lava` sparks for incendiary rounds via `Level::addTerrainParticleEffect` / `Level::addParticle` with cone-spread velocities along the hit face normal, respecting `render.json` (`hit_particle_enable`, `hit_extra_particle_enable`, `hit_particle_max_distance`).
  - Supports gun/ammo display `hit_surface_particles` overrides (`count` / `count_min` / `count_max` / `count_range`, `life_time`, `color`, `scale`, `surface_offset`, `random_offset`, `normal_speed`, `random_speed`, `spread_angle`) even when `enable_bullet_hole` is `false`.

### Fixed
- Fixed 3D block icons in the Gun Smith Table (`GunSmithTableScreen`) material list having their front-facing isometric corner clipped by the near plane by pushing a safe Z depth offset onto `worldMatrixStack` around `ItemRenderer::renderGuiItemNew`.

### Changed
- Updated `docs/ROADMAP.md` to mark verified `0.4.158–0.4.159` optical sight and admin command items complete and outline the three Milestone 2 remaining block/item batches.

## [0.4.159] - 2026-11-27

### Added
- Embedded Java's built-in `tacz:misc/blood_strike_1` commemorative painting recipe (`resources/tacz/data/recipes/misc/blood_strike_1.json`) in `TaczBuiltinAssets.h`, loaded before gunpack recipes in `GunPackRegistry::load` so `tacz:misc` remains populated even under `/tacz config defaultTableLimit true`, with localized Java `nbt.display.Name` resolution in workbench UI and item tooltips.
- Registered `/tacz debug pegboard <count> <same|different> [pos]` overload with Java `.lang` localization keys across all 16 Bedrock languages (`tacz:gun_pegboard` block itself arrives in Milestone 2 Batch 2).
- Expanded `bedrockParticle()` and `ParticleType` mappings in `AmmoVisual.h` / `AmmoEffects.cpp` (`end_rod`, `crit`, `flame`, `lava`, `cloud`, `poof`, `campfire_cosy_smoke`, `large_smoke`, `portal`, `dragon_breath`).

### Changed
- Matched `/tacz debug <enable>` chat/console output verbatim to Java `DebugCommand` (`"TacZ Debug Mode is Turn On"` / `"TacZ Debug Mode is Turn Off"`), removed non-Java `commands.tacz.debug.on`/`.off` `.lang` keys, and removed `acos` clamping in `gun::melee::debugRangePoints` for exact Java `GunMeleeDebug.showRange` parity.
- Upgraded `TextShow` procedural bitmap font to `256x96` (`16x16` cells, `0.5` GUI px/texel) thin-stroke Minecraft Unicode glyph proportions, `§0`–`§f`/`§r` color formatting, full-bright unshaded `(0, 1, 0)` normals + `mNextUV[1]` + `ignoreLighting = true` + emissive MERS for crisp `#FFFF00` XM157 readouts.

### Fixed
- Fixed XM157 ballistic impact prediction box failing to lock onto synced BDS mobs (`ClientLevel::getRuntimeActorList()` + `forEachPlayer()` + inside-AABB clip handling + `entity_beam_additive` blend + Java staleness/aim guard).
- Fixed AWP (`.338`) and other non-campfire bullet trail particles spawning 29–58m late by emitting `age == 0` trail particles via `client->getLevel()` without waiting for native `AddActorPacket` arrival (while respecting Java's 3m owner exclusion sphere).

## [0.4.158] - 2026-11-27

### Changed
- Matched Java's `FirstPersonRenderGunEvent` `SecondOrderDynamics(0.35f, 1.2f, 0.3f)` transition curve (`ScopeViewSwitcher`) when switching scope views, and allowed `V` zoom switching during firing/reloading/bolting while aiming.
- Locked firing sound volume to the calibrated squared scale (`0.64` loud / `0.36` silenced) and removed the temporary `/tacz volume` command.
- Wired `/tacz debug <enable>` to spawn `minecraft:basic_flame_particle` melee range cones matching Java `GunMeleeDebug::showRange`.
- Localized `/tacz config`, `/tacz overwrite`, `/tacz debug`, and `/tacz reload` chat outputs across all 16 Bedrock `.lang` tables using native `CommandOutputParameter` translation keys.

### Fixed
- Fixed giant black `division`/`ocular` mesh rings appearing outside first-person ADS on 3D scopes (such as LPVO/XL50/ACOG) by separating `GunVisual::opticFrame` for first-person `drawScope`/`drawTextShowsAndPrediction` while always evaluating/baking `frame` & `vertices` with `model::attachmentVisibility`.

## [0.4.157] - 2026-11-27

### Added
- Java TaCZ 1.2.0 complete 20-language port (`ca_es`, `da_dk`, `de_de`, `en_us`, `es_es`, `eu_es`, `fr_fr`, `id_id`, `it_it`, `ja_jp`, `ko_kr`, `pl_pl`, `pt_br`, `ru_ru`, `th_th`, `tr_tr`, `uk_ua`, `vi_vn`, `zh_cn`, `zh_tw`) including Crowdin sync updates and 16 Bedrock RP `.lang` tables.
- Multi-zoom `V` key cycling (`ZoomPacket`, `AttachmentSCOPE/tag/ZoomNumber`, built-in multi-zoom fallback, `zoom[]`/`views[]`/`views_fov[]` smooth transitions, `"zoom"` audio) mutually exclusive with hip-fire `V` melee.
- Multi-ocular & combo scope support (`ocular`, `ocular_scope*`, `ocular_sight*`), CPU `clipInside` reticle/division rendering (`division`, `division_2`, illuminated reticles at `(15, 15)` light, true 3D parallax reflex/holographic reticles without blocking opaque lenses).
- Gun & attachment `text_show` 3D procedural ASCII rendering (`%ammo_count%`, `%player_name%`, `%rangefinder%`), client rangefinder raycast + ballistic drop prediction box (`rangefinder_impact_prediction_pos` / XM157), and `ClientReload` runtime particle release.
- Authoritative `/tacz config <defaultTableLimit|serverShootNetworkCheck|serverShootCooldownCheck> <state>`, `/tacz overwrite <enable>`, `/tacz debug <enable>`, and temporary A/B `/tacz volume <normal|squared>` (`0.8/0.6` vs `0.64/0.36`) with `ServerConfigSyncPacket`.

## [0.4.156] - 2026-11-25

### Added
- `.zip` gunpack archive support via `ZipPackSource` (`zlib v1.3.2` static, ZIP64 & UTF-8 Chinese filename support, zero persistent Windows file lock, clean hot-unload behavior) wired into `GunPackRegistry::loadFolder`.
- Pure-C++ gun smith table (`tacz:gun_smith_table`) block registration (`BlockDefinitionGroup::loadResources` + `digestServerBlockProperties` + `BlockPalette::cacheBlockComponentData`), `BlockShape::BlockActorRendererOnly` block graphics, native `VanillaBlockActor` (`createBlockActor` / `loadStatic`), and dynamic 3D world/item/baked isometric GUI icon renderer (`src/block/WorkbenchBlock.*`, `src-client/client/render/WorkbenchRenderer.*`, `src/model/WorkbenchRender.h`, `docs/WORKBENCH-BLOCK-HOOKS-0.4.156.md`), replacing all static BP/RP block JSON/geo/texture files.
- Authoritative BDS→Client crawl policy sync (`CrawlConfigPacket`: `enableCrawl`, `enableCrawlWithoutGun`) and `CrawlIntent` v2 defaults (`holdToCrawl = true`, `enableCrawlWithoutGun = false`) with automatic one-time migration from unmodified `0.4.155` configs.

### Fixed
- Eliminated Creative Inventory attachment expand lag and restored Shift-hover compatible guns grid: `PackTooltip` no longer scans supported guns during `getFormattedHovertext` and memoizes standard attachment tooltips; `forEachSupportedGun` reuses cached `packs.ruleTags()` and avoids JSON clones; `GunHud` raises `AttachmentTooltipKeyLimit` to `4096`, caches `supportedGuns` lazily on Shift+paint, and recovers evicted/reloaded attachment tooltips via embedded `decodeTooltipIdentityMarker`. Also cached hovered attachment tooltips in `GunSmithTableScreen`.
- Fixed pure-white quad fallback on missing/moved slot PNGs (`slotTextureReady` / PNG validation before `UIBatchType::Default`), removed leftover `F9` `tacz_tooltip_diag` keybinding, and pruned removed gunpack items & refreshed stale group icons on `/tacz reload` across server & client `CreativeItemRegistry` (`MCAPI`-only).
- Aligned C-key crawling 1:1 with Java: modifier-tolerant `matchesCrawlKey` (`W+Ctrl+C` & `Shift+C`), OS key-repeat coalescing, modifier-release handling for chords, sprint preservation across crawl via existing `AimSprint*` hooks, and prone/swimming slung gun pose (`SlungBodyPose`, `SwimAmountComponent`, `ActorRotationComponent`, `is_paperdoll`) in 3P world and HUD PaperDoll.
- Fixed Gun Smith Table placement (`PlayerPlacingBlockEvent` offsetting clicked block by `event.face()` / `canBeBuiltOver`), switched `tacz:bullet` to `"runtime_identifier": "minecraft:snowball"` (no health bar) with relaxed `BulletExperiment` interpolator gate, added Java `LightTexture` warm red→black cooling curve & `enable_bullet_hole` toggle for bullet holes, and aligned tracers 1:1 with Java (removed `2.5 px` width floor, uniform `(0,1,0)` vertex normals to eliminate prism shading, interpolated short-range hit endpoints, and captured early interpolated `firstTracer`).

## [0.4.155] - 2026-11-24

### Added
- Streamlined `/tacz` to 7 subcommands, removed 21 obsolete debug files, and added thread-safe `/tacz reload`, `/tacz attachment_lock`, PaperDoll slung guns, vanilla TargetBlock redstone & block `onProjectileHit`, C-key crawling MVP, Creative Inventory integration, and Gun Smith Table MVP.

## [0.4.154] - 2026-11-24

### Fixed
- Eliminated the glowing quad artifact on the `charged_creeper` additive muzzle flash layer under Arke shader packs (whose `gbuffers_armor_glint` / `SRC_COLOR, ONE` disables alpha testing) by adding `premultiplyEnergyRgba` (`alpha < 26` cleared to `(0,0,0,0)` matching Java `rendertype_energy_swirl.fsh`, RGB premultiplied by alpha) and binding the resulting `energyTexture` specifically for layer 1.
- Switched tracer rendering to Java-exact single-pass `entity/basic_bullet.png` + `charged_creeper` (`RenderType.energySwirl` counterpart) with `UV_ANIM = (15, 15, 1, 1)`, pure Java `tintTracerRgba` (alpha preserved at 255), full-emissive `MERS` (`G=254`), and 4-layer back-to-front convex box quad sorting (`halo_back -> core_back -> core_front -> halo_front`) (`src/model/AmmoVisual.h`, `src-client/client/render/AmmoEffects.cpp`, `tests/TracerTests.cpp`).
- Added PaperDoll 3D held gun/attachment/ammo rendering (`isThirdPersonPaperDollPass`, preserving PaperDoll UI scale by undoing only Bedrock's `0.375` item scale in `thirdPersonJavaHandMatrix`, using forward held materials, and avoiding `context.mImpl` dereference) (`src/model/ThirdPersonTransform.h`, `src-client/client/render/GunRenderer.cpp`, `tests/ThirdPersonGunTests.cpp`).
- Standardized command registration per LeviLamina conventions: moved `ServerCommandRegisterEvent` subscription to `TaczMod::load()` with idempotent `registeredRegistry` guard, eliminated client/server root command collisions (`/tacz`, `/taczhole`) that corrupted `CommandRegistry::mParseTables` and broke `/time <space>` autocomplete & `/cliversion`, fixed `/tacz guns` player `output.success`, removed all 15 obsolete client debug commands and 33 obsolete server debug overloads, and added read-only `[cmd-audit]` logging (`src/mod/TaczMod.cpp`, `src-server/server/ServerProbe.h/.cpp`, `src-server/server/BulletSystem.cpp`, `src-client/client/ClientProbe.cpp`, and cleaned client modules).

## [0.4.153] - 2026-11-24

### Fixed
- Defaulted the refit screen gun property diagram panel to collapsed (`DefaultHidden = true`), matching Java `GunRefitScreen.HIDE_GUN_PROPERTY_DIAGRAMS = true` on game startup.
- Clipped first-person muzzle flash quads against the active optical scope lens `ScopeFrame::window` in `drawMuzzle` using `model::scope::disjoint` / `subtract`, excluding first-person muzzle flash inside the scope lens while keeping world particles visible through the lens.

## [0.4.152] - 2026-11-24

### Fixed
- Parsed `adapter` in `AttachmentDisplay` (`parseAttachmentDisplay`) and stored installed attachment adapter bone names in `GunRenderState::adapterNodes`, rendering matching direct children under `attachment_adapter` (such as `ar_stock_adapter` when installing `tacz:stock_tactical_ar` on `tacz:ak47`) instead of hiding all `attachment_adapter` children.
- Aligned refit screen slot selection with Java `GunRefitScreen`: opening the refit screen leaves no slot selected (`selected = -1`, overview `refit_view`), clicking the active slot toggles selection off back to `-1`, and clicking a disallowed slot resets active selection to `-1` and uploads edited colors.

## [0.4.151] - 2026-11-24

### Added
- Wired suppressor fire sound switching (`silence` at `0.6f` base volume vs `shoot` at `0.8f`, including burst follow-ups and `exclusive_attachments` overrides; `shoot_3p`/`silence_3p` registered in `HighFrequency` concurrency category).
- Wired attachment melee sources (M5): resolved muzzle bayonet and stock attachment `melee` data with Java `Muzzle > Stock > Default` precedence on both client and server, connected `bayonet_muzzle` / `bayonet_stock` / `bayonet_push` animations and `melee_bayonet` / `melee_stock` / `melee_push` sounds with pitch variation, and applied attachment melee status `effects` on server hit via `MCAPI` `MobEffect::getByName` / `MobEffectInstance` / `Actor::addEffect`.
- Implemented local player third-person shell ejection (`drawThirdPersonShells` inside `ItemInHandRenderer::renderItem`): captures world-space ejection poses in a separate 3P queue anchored against camera movement, clears cross-perspective queues on F5 switch, and renders with Arke-compatible cutout material (zero new hooks).

## [0.4.150] - 2026-11-24

### Fixed
- Aligned first-person muzzle smoke spread and spawn position with Java TaCZ 1.2.0: switched unconfigured 360-degree smoke back to native Bedrock `"direction": "outwards"` (unit-length radial velocity instead of unnormalized random vectors), zeroed world-space sphere `offset` while advancing the first-person spawn origin along the barrel (`muzzle_flash_offset / 16 + 0.12`), and scaled first-person smoke initial speed by `firstPersonWorldParticleScale` alongside smoke size so puffs no longer clump at the muzzle.

## [0.4.149] - 2026-11-23

### Fixed
- Removed the `targetAlpha = 180` alpha boost on runtime lit-additive muzzle smoke textures so `smoke_strip.png` keeps its exact Java `64/255` opacity and no longer stacks into an opaque white cloud during sustained fire.
- Hidden offhand attachments and ammo in both first-person and third-person views when the player's main hand holds a TaCZ gun (matching Java while preserving `offhand_show` slung offhand guns).
- Mapped invalid `(0, 0)` XY pixels in LabPBR `*_n.png` normal maps to flat tangent-space normals `(128, 128, 255)` instead of extreme sideways normals.

## [0.4.148] - 2026-11-23

### Fixed
- Fixed runtime muzzle smoke and third-person muzzle flash spawning 0 particles (`particles=0`): restored the required `variable.` prefix on `MolangVariableMap` keys (matching `CampfireTrail` / `ParticleProbe`), restored Java-faithful smoke RGB/speed/lifetime with `targetAlpha = 180` and directed `_directed` split emitters (`variable.sdx/sdy/sdz/ssp`), and lifted sub-tick `muzzle_flash` `max_lifetime` (`0.02s -> 0.06s`) so third-person muzzle flashes survive a Bedrock tick.
- Fixed first-person offhand attachment and ammo placement in `FirstPersonObjectHook` by drawing relative to the saved pre-hand camera matrix with mirrored left-hand placement instead of Bedrock's far-edge 2D icon transform.

## [0.4.147] - 2026-11-23

### Fixed
- Fixed `FirstPersonObjectHook` (`ItemInHandRenderer::renderObject`) offhand identification: replaced the mismatching `getRenderCallAtFrame` pointer comparison with view-space hand-side detection (`selected.isNull()` or left-hand `localPos.x < 0` relative to the pre-hand matrix) so offhand TaCZ guns are hidden and offhand attachments/ammo render their 3D/2D models.
- Compensated Bedrock's sRGB-to-linear darkening on lit-additive muzzle smoke textures (`RGB -> 230`, `alpha -> 220`), restored string Molang `particle_initial_speed` (`"1.2"`), and added live `ParticleSystemEngine` emitter/particle count telemetry to verify smoke spawning.

## [0.4.146] - 2026-11-23

### Fixed
- Replaced the translated gunpack muzzle smoke `"outwards"` string direction with an explicit 3-element Molang direction vector array and tuned expansion speed/lifetime (`1.4` blocks/s, `0.18–0.32s`) so muzzle smoke reliably spawns and visibly expands around the barrel in Bedrock 1.10.0 legacy Snowstorm.
- Added an approved `MCAPI` hook on `ItemInHandRenderer::renderObject` (with `getRenderCallAtFrame` pointer matching, runtime self-check, and safe fallback; documented in `docs/FP-OFFHAND-HOOK-0.4.146.md`) to intercept first-person offhand TaCZ guns, attachments, and ammo when holding an empty or vanilla main hand.

## [0.4.145] - 2026-11-23

### Fixed
- Fixed runtime muzzle smoke invisibility by emitting `tacz:muzzle_flash_smoke` (`direction: "outwards"`) with an empty native `MolangVariableMap`, avoiding C++ `MolangScriptArg` ABI mismatch when Bedrock evaluates `v.smoke_*` variables.
- Fixed first-person offhand TaCZ item interception when holding a non-TaCZ item or empty main hand: Bedrock calls `ItemInHandRenderer::renderItem` with `renderingMainHand = true` and `flags = 0x21` inside native `renderFirstPerson`, so offhand interception now matches any TaCZ item during `inNativeFirstPersonRender`.
- Restored `LaserDraw` to its original `0.4.139` state and removed redundant `_n`/`_s` Raw PBR uploads per Arke developer guidance (aligning MERS subsurface mapping to `(B - 65) * 255 / 190`).

## [0.4.144] - 2026-11-23

### Fixed
- Restored first-person laser dark/night glow by returning first-person lasers to `entity_beam_additive` (same as third-person lasers).
- Restored Java's unified `basic_bullet` additive tracer appearance (removing the `1.5x` translucent white outer shell and dark lit core split) while retaining `tracer_size`, simulated position/velocity, 1-tick endpoint hold, and minimum midpoint width.
- Restored `MinEngineVersion 1.10.0` for runtime gunpack Snowstorm smoke effects, kept original RGB and `1.0x` emission speed with Java-matched `targetAlpha = 180`, and logged smoke `size`/`vel`/`count` parameters.
- Fixed first-person offhand TaCZ item interception inside native `renderFirstPerson` when holding a non-TaCZ item or empty main hand.

## [0.4.143] - 2026-11-23

### Fixed
- Rewrote the Java SBM `v.smoke_dir_n` direction template in `ParticleTranslation.cpp` into native Bedrock `"outwards"` (for unconfigured 360° smoke) plus a `_directed` companion using a minimal 3-variable expression (`sdx`/`sdy`/`sdz`/`ssp`), emitting one split emitter per configured muzzle smoke direction.
- Changed `GunDisplay::thirdPersonAnimation` default from `"empty"` to `"default"` (fixing `tacz:deagle` and other guns omitting the field) and implemented Java's `"minigun"` hip-level third-person pose.
- Switched first-person laser beams to Bedrock's built-in `common()/lightning` material (`SourceAlpha / One` additive, `depthWrite = 1`, unlit fullbright) so lasers stay bright in unlit rooms at night while rendering in front of clouds under Arke shader packs.
- Improved tracer visibility and length in both vanilla and Arke by parsing `bullet.tracer_size`, using simulated interpolated positions/post-step velocities with a 1-tick server endpoint hold, and drawing a full-bright core + additive halo with a 2.5px minimum projected midpoint width.

### Added
- First-person offhand handling (hides offhand TaCZ guns like Java; renders offhand attachments and ammo with their 3D or 2D-extruded pack models) and third-person `hotbar_show` rendering for unselected hotbar guns slung on the player's body.

## [0.4.142] - 2026-11-23

### Added
- Enabled `minecraft:allow_off_hand: true` on `tacz:modern_kinetic_gun`, `tacz:attachment`, and `tacz:ammo` so guns, attachments, and ammo can be placed in the offhand slot.
- Parsed Java TaCZ 1.2.0 `offhand_show` (`pos`, `rotate`, `scale`) in `GunDisplay` and rendered offhand guns slung on the player's body/back in third-person, first-person shadow, and remote player views inside the existing `ItemInHandRenderer::renderItem` hook (zero new hooks, Arke-compatible).

## [0.4.141] - 2026-11-23

### Fixed
- Avoided Bedrock Molang's incompatible `math.acos` / `v.particle_random_3..4` angle-mode branch in `muzzle_flash_smoke.particle.json`: unconfigured full-sphere smoke (`spread >= 170°`) now uses `smoke_dir_n = 0` (native sphere outward), while configured multi-direction guns/muzzles convert their cone half-angle to `smoke_angle_mode = 0` (`spread = tan(angle)`), restoring visible multi-directional muzzle smoke.
- Passed `ignoreLighting = true` to `ActorShaderManager::setupShaderParameters` for first-person depth-writing lasers (`gunMaterial(7)`) so lasers stay bright in the dark while still rendering in front of clouds under Arke shaders.

## [0.4.140] - 2026-11-23

### Fixed
- Switched first-person laser beams in `GunRenderer.cpp` to the native depth-writing held blended material (`gunMaterial(7)`, matching Java `BeamRenderer`'s `COLOR_DEPTH_WRITE`) so first-person lasers render in front of volumetric clouds under Arke shader packs while keeping third-person beams additive.

## [0.4.139] - 2026-11-23

### Fixed
- Applied two-handed third-person gun arm poses to the local player even in first-person perspective so first-person real-time player shadows (e.g. under Arke shaders) and reflections show the proper two-handed holding and ADS stance.

### Added
- Runtime LabPBR (`*_n.png` / `*_s.png`) loading and Bedrock PBR conversion (`src/model/LabPbrConverter.h`) for gun, attachment, slot-adapter, and ammo textures: converts LabPBR 1.3 normal and specular maps in memory to Bedrock tangent-space Normal and MERS textures, attaches them to `BedrockTexture::mBedrockNormalTextureData` / `mBedrockMERSTextureData`, and uploads companion `_n`/`_s` textures with full lifecycle cleanup.

## [0.4.138] - 2026-11-23

### Fixed
- Set `MinEngineVersion` to `1.21.0` when deserializing runtime gunpack Snowstorm particle effects in `RuntimeParticles.cpp` (keeping particle `format_version` at `1.10.0`) and clamped cone `smoke_spread` to `179.9°` so Bedrock Molang evaluates `math.acos(...)` cleanly without producing `NaN` particle velocities.

## [0.4.137] - 2026-11-23

### Fixed
- Removed the erroneous `variable.` prefix when populating Bedrock `MolangVariableMap` keys in `RuntimeParticles.cpp` so runtime Snowstorm particles (`tacz:muzzle_flash_smoke`, `tacz:muzzle_flash`) actually read `smoke_dir_n`, `smoke_dir0..3`, `smoke_spread`, `smoke_vel`, `smoke_size`, `smoke_count`, and `muzzle_scale`.
- Propagated ancestor `UIControl::mAlpha` when drawing custom pack slot icons in `GunHud.cpp` so hotbar guns, ammo, and attachments fade smoothly with Screen Animations.
- Added missing `output.success(...)` calls to `/tacz give gun`, `/tacz setgun`, `/tacz give ammo`, and `/tacz ammo` (reported during Arke shader compatibility testing) so `/execute`, command blocks, and scripts treat successful runs as succeeded.

## [0.4.136] - 2026-11-23

### Fixed
- Fixed hotbar gun, ammo, and attachment icons flashing back to vanilla placeholders during Screen Animations when opening or closing the inventory/pause menu by resolving `hotbar_items` on non-container scenes regardless of the top screen name.
- Restored full Java third-person muzzle smoke velocity (`smoke->speed`, removing the accidental `0.4x` hand-scale clamp) and softened lit additive smoke alpha (`220 -> 135`) to match Java's horizontal spread distance and translucency.

## [0.4.135] - 2026-11-23

### Fixed
- Restored additive (`particles_add`) blending for lit muzzle smoke particles with lifted alpha density (`64 -> 220`) and removed the extra `1.45x` / `1.6x` size bloat (keeping only Java's `firstPersonWorldParticleScale`), matching Java's crisp white additive smoke color and density.

### Added
- Lower-layer GUI item icon hooks (`ItemRenderer::renderGuiItemNew`, `ItemRenderer::renderGuiItemInChunk`, `MinecraftUIRenderContext::$beginSharedMeshBatch` / `$endSharedMeshBatch`, all `MCAPI`, documented in `docs/GUI-ICON-HOOKS-0.4.135.md`) so third-party client mods such as Lamium (Offhand slot, Shulker/Bundle previews, HeldItem overlay) render TaCZ gun/ammo/attachment pack icons automatically whenever a real NBT `ItemStack` is passed.

## [0.4.134] - 2026-11-23

### Fixed
- Matched Java TaCZ 1.2.0 muzzle smoke visual thickness and size by mapping lit smoke particles (`minecraft:particle_appearance_lighting`) to `particles_blend`, lifting low-alpha smoke strip textures (`maxA <= 96`) to full visible density, and applying Java's first-person FOV world-particle scale (`tan(worldFov/2) / tan(modelFov/2)`) plus size parity.
- Added a 2D extruded item mesh fallback (`src/model/ItemCardMesh.h`) for ammo without 3D models so first-person, third-person, dropped, and item-frame views render the ammo's actual pack icon instead of the vanilla placeholder texture.

## [0.4.133] - 2026-11-22

### Fixed
- Parsed Java TaCZ 1.2.0 `smoke_directions`, `smoke_spread_angle`, `smoke_direction`, and `smoke_spread` from both gun display `muzzle_flash` and muzzle attachment data (with attachment priority and `smoke_hider` / `smoke_speed_scale` / `smoke_count_scale` multipliers), transforming up to 4 configured local directions into world space and falling back to uniform 360° spherical diffusion (`smoke_spread=180`) when unconfigured.
- Fixed first-person muzzle smoke spawning at world origin `(0, 0, 0)` because `ScreenContext::camera.mPosition` is zeroed in the first-person hand pass; now anchors to the real world camera/eye position plus camera-to-world rotated `muzzleOffsetCache` (`tracerView`) and emits for silenced muzzles unless `smoke_hider <= 0`.

## [0.4.132] - 2026-11-22

### Fixed
- Set item-frame 3D wall clearance to Java's exact `1/16` block (`7/16` from block center) now that the 180° Y-axis facing flip is in place.
- Stopped double-rotating `rightSleeve` / `leftSleeve` in third-person gun poses so player sleeves follow their parent arm bones with the exact 1x rotation.
- Supplied muzzle world forward cone variables (`smoke_dir_n`, `smoke_angle_mode`, `smoke_spread`, `smoke_dir0/u0/v0`) to runtime Snowstorm muzzle smoke particles so smoke projects forward along the barrel instead of diffusing randomly.

### Added
- First-person firing muzzle smoke emission via the runtime Snowstorm particle system.

## [0.4.131] - 2026-11-22

### Changed
- Upgraded LeviLamina SDK target to **26.60.9** (client & server) and tuned item-frame wall clearance to `1.5/16` blocks (`0.5 - 6.5/16`) to match Java's exact frame offset.

### Added
- Pure C++ third-person two-handed gun holding and aiming arm poses via `ActorSkeletalAnimationPlayer::$applyToPose` (no `player.entity.json` resource pack overrides), moving the held gun with the raised right arm.
- Runtime dynamic gunpack Snowstorm `.particle.json` translation, texture upload (`UserPackage`), `ParticleEffectGroup` registration, and third-person muzzle smoke emission without writing to resource packs.

## [0.4.130] - 2026-11-22

### Fixed
- Flipped item-frame 3D models by 180° around Y to match Java `ItemFrameRenderer`'s outward facing direction and increased wall clearance from `1/16` to `2.5/16` blocks so framed guns, attachments, and ammo sit cleanly in front of the frame backplate.

## [0.4.129] - 2026-11-22

### Added
- First-person 3D rendering for held standalone attachment items and 3D ammo boxes in `ItemInHandRenderer::renderFirstPerson`, matching Java `attachment.json` and `ammo.json` first-person display transforms.
- Item frame (`minecraft:frame` / `minecraft:glow_frame`) 3D rendering via `BlockActorRenderDispatcher::render` for framed TaCZ guns (with installed attachments and slot adapters), standalone attachments, and 3D ammo boxes using `fixed` locators and `transform.scale.fixed`.

## [0.4.128] - 2026-11-22

### Fixed
- Third-person laser beams now reflect live refit HSV slider color previews in real time before closing the refit screen.
- Dropped 3D TaCZ items now use Bedrock's animated `ActorRenderData::position` and shrinking scale, restoring the pickup fly-to-player animation.
- Right-clicking an item frame (`minecraft:frame` / `minecraft:glow_frame`) while holding a gun now passes through to Bedrock's native interaction instead of triggering ADS, matching Java `ClientPreventGunClick`.
- Near-muzzle bullet tracers now render immediately from client-simulated positions before the native bullet actor enters the render queue, and upload both windings of the double-layered `basic_bullet` geometry for full `NO_CULL` additive glow.

## [0.4.127] - 2026-11-22

### Added
- Third-person 3D laser beam rendering for guns (`laser_beam`) and installed attachments (`laser_beam` / `laser_beam_<n>`) using `third_person_length` / `third_person_width` and `entity_beam_additive`.
- Dropped item 3D rendering via `ItemRenderer::$render` for dropped guns (including installed attachments and slot adapters), standalone attachments, and 3D ammo boxes using `ground` locators and `transform.scale.ground`, plus a read-only non-InHand probe for ItemFrames.

### Changed
- Upgraded bullet tracer flight models to Java TaCZ's double-layered `basic_bullet` geometry with embedded `basic_bullet.png` and `entity_beam_additive` glowing rendering on Normal/Deferred backends.

## [0.4.126] - 2026-11-22

### Fixed
- Undid Bedrock's inward +5px (`+5/16` bone-space X) 2D held-item translation and restored the 0.9375 player model scale in `thirdPersonJavaHandMatrix`, aligning third-person guns, standalone attachments, and standalone ammo to the player's right hand palm.

## [0.4.125] - 2026-11-22

### Fixed
- Replaced the empirical `-90°` third-person yaw with the exact Bedrock-to-Java hand basis conversion (`Rz(-20°) * Rx(90°) * Rz(-60°) * Rx(-90°) * Ry(180°)`), undoing Bedrock's hardcoded 2D held-item rotation (`Rz(60°) * Rx(-90°) * Rz(20°)`) before applying Java `ItemInHandLayer`'s `Rx(-90°) * Ry(180°)` transform.

## [0.4.124] - 2026-11-22

### Fixed
- Applied a default -90° Y-axis (90° clockwise) third-person hand-alignment rotation for guns, standalone attachments, and standalone ammo to match Bedrock's `rightItem` hand orientation.

### Removed
- Removed the non-functional `/tacz3p align` client command registration.

## [0.4.123] - 2026-11-22

### Fixed
- Applied Java `models/item/attachment.json` third-person display transform (`translation=[0, 1/16, 1/16]`, `scale=0.55`) to held standalone attachments and unified third-person hand-alignment transforms across guns, attachments, and ammo.

### Added
- Added client-local `/tacz3p align` diagnostic command and first-draw hand basis logging for verifying third-person hand alignment.

## [0.4.122] - 2026-11-22

### Fixed
- Normalized Bedrock's pre-scaled third-person hand matrix basis before applying `transform.scale.thirdperson`, fixing undersized third-person gun models.

### Added
- Third-person 3D rendering for held standalone attachment items and 3D ammo boxes (using `display/ammo` models and `transform.scale.thirdperson`, with automatic 2D fallback for ammo without 3D models).

## [0.4.121] - 2026-11-22

### Added
- Third-person held gun 3D rendering via `ItemInHandRenderer::renderItem`, drawing the gun's 3D geometry with `transform.scale.thirdperson` and `thirdperson_hand` positioning alongside installed attachments and slot adapters for both local third-person view and remote players.

### Removed
- Disabled the non-functional `DataDrivenRenderer::$render` third-person probe hook from 0.4.110.

## [0.4.120] - 2026-11-21

### Fixed
- The refit screen attachment list now filters by the active slot adapter selected on each gun slot and refreshes immediately when the slot adapter changes, hiding incompatible attachments.

### Added
- First-person 3D rendering for active slot adapters (such as riser rails like `tacz:riser_rail_high`), applying each adapter's `mount_offset` to the installed attachment, attachment laser beams, and ADS scope sight alignment.

## [0.4.119] - 2026-11-21

### Fixed
- First-person additive laser beams (`entity_beam_additive`) now bind the uploaded white `beam.png` texture instead of an empty texture variant. This prevents RenderDragon from sampling the `#FF00FF` missing-texture checkerboard, which turned `#FFFFFF` white lasers magenta/pink and made pure green lasers invisible.

## [0.4.118] - 2026-11-21

### Fixed
- First-person 3D laser beams now render with Bedrock's native `entity_beam_additive` material (`SourceAlpha / One` additive blending, `DisableDepthWrite`, fullbright vertex color fade) on Normal and Deferred backends instead of opaque-start alpha blend, matching Java's translucent laser appearance. RTX and unresolved material lookups retain the textured fallback.

## [0.4.117] - 2026-11-21

### Added
- Shift-expanded attachment tooltips in the inventory and on the refit screen now draw Java's semi-transparent cyan `Supported Guns:` banner and 16-column weapon slot icon grid for all compatible guns instead of a truncated text list, with per-frame PNG upload budgeting to prevent first-hover stutter.
- First-person 3D laser beam rendering for guns (`laser_beam`) and installed attachments (`laser_beam` / `laser_beam_<n>`), matching Java's `BeamRenderer` dimensions, fade-out, fullbright blend, embedded `beam.png` fallback, and live colour preview while dragging the refit screen HSV sliders.

## [0.4.116] - 2026-11-21

### Changed
- Self-drawn attachment tooltips in the inventory and all hover tooltips on the refit screen now match Bedrock's live tooltip style. They capture the active `HoverTextRenderer` nine-slice layer and texture path at runtime (defaulting to `textures/ui/purpleBorder` from the active resource pack stack before any inventory hover), apply native `(textW + 9, textH + 8)` sizing and `+(5, 5)` text insets without shadow, flip to the left of the cursor near the right edge, and fall back to the solid frame only when texture data is unavailable.

## [0.4.115] - 2026-11-21

### Added
- Press F9 from the in-world HUD to start 30 seconds of tooltip style diagnostics. The key can be rebound and samples the same data as `/tacztooltip diag 30`. Startup logs report the key and command registration separately. In-game key delivery is pending verification.

## [0.4.114] - 2026-11-20

### Fixed
- Recognized inventory attachments now use the self-drawn tooltip from the first visible hover. Holding or releasing Shift updates the support list in the same tooltip path. The diagnostic native mode uses the engine's prepared layout when it matches the selected text and falls back in the same frame when it does not.
- Attachment tooltips preserve the pack footer's Java color and omit Java-only underline and strikethrough codes that Bedrock reads as colors. This restores the cyan footer for `ccrp:laser_peq15`. In-game checks are pending.

## [0.4.113] - 2026-11-20

### Added
- `/tacztooltip diag <seconds>` now samples the current native inventory tooltip layout, nine-slice layer metadata, and font metrics. It also records the box and text geometry of self-drawn inventory and refit attachment tooltips. Sampling defaults to off and is capped at 12 style lines per diagnostic window. See [the in-game checklist](https://github.com/MRUIAW/TACZ-Bedrock/blob/v1.2.0-beta.3/docs/TIP-STYLE-DIAGNOSTICS.md). Runtime sampling is pending.

## [0.4.112] - 2026-11-20

### Added
- The refit screen now makes the sounds Java's `GunRefitScreen` makes. Every button plays the vanilla UI click on press (`random.click`, through the client instance's `playUI`): attachment slots, list entries, the unload button, the page arrows, the fire mode `S` button, the diagram show/hide button and the variant and adapter buttons. A disabled adapter button stays silent. The laser colour sliders are silent while pressed or dragged and click once on release.
- Installing an attachment plays the `install` sound of its display JSON `sounds` entry when the request is sent. Unloading plays `uninstall` only when the inventory has room for the attachment. Attachment displays now parse the `sounds` map (string or object form) with the same parser the gun displays use, and a sound file named by a pack but not shipped is logged as `[attachment-assets] <id> missing: ...`.
- Not verified in game: whether `playUI` is audible on this client. If it is silent, a UI sound call has to be requested from LeviLamina.

## [0.4.111] - 2026-11-20

### Fixed
- Laser attachments now show the laser colour line in their tooltip (Java `ClientAttachmentItemTooltip`): `Laser Color: #RRGGBB`, using the colour stored on the item when there is one and the display's `laser.default_color` otherwise, placed after the recoil push, flash hider and smoke hider lines and before the zoom line. Attachments without a laser config and without a stored colour show no line. The refit screen tooltip passes the installed or listed attachment's own colour.
- Limitation: the tooltip text can only carry the 16 legacy colour codes, so the line is tinted with the nearest of them (black and dark blue are skipped because they are unreadable on the dark box). The hex text is exact. True 24-bit colouring would need per-line colour support in both tooltip renderers.
- Not a bug: the title of `tacz:laser_peq15` shows the raw key `tacz.attachment.laser_peq15` because the default pack has no language entry for it, the same as Java.

## [0.4.110] - 2026-11-18

### Added
- Read-only third-person render probe for the stage 7 third-person gun work. A hook on
  `DataDrivenRenderer::$render` (actor rendering) calls the native render first and then only counts what it saw:
  whether the actor is a player, the local or a remote one, the camera perspective, and whether the held item is
  a TACZ gun. It draws nothing and changes nothing. Off by default; `/tacz3p probe 1` starts it, `/tacz3p probe 0`
  stops it and logs a summary, `/tacz3p status` logs the current counts as a `[3p-probe]` line. The hand bone
  matrix is not read yet.

## [0.4.109] - 2026-11-18

### Added
- Refit screen controls for attachment variants, slot adapters and laser colour, like Java `GunRefitScreen`.
  - Variant column (78x12 buttons) for the selected slot's installed attachment: "Standard" plus one button per
    variant, the current one marked with `> `. A click sends the choice to the server.
  - Slot adapter column for the selected slot type: "None" plus one button per adapter. Choices the installed
    attachment would not allow are dimmed and show the "unload first" tooltip. A click returns the attachment
    list to page 0.
  - Two laser colour sliders (hue and saturation, 120x16, step 0.01) for a laser attachment, or for the gun's own
    laser in the overview view. Dragging changes the colour live. The colour goes to the server when the screen
    closes, when another slot is selected, and before an install or unload.
  - On a small window, columns that would leave the screen are skipped, and on the first slot the variant column
    stops at the attachment list's left edge (Java draws it over the list).
- Adds the Java language keys `gui.tacz.refit.variant_default`, `adapter_none` and `adapter_requires_unload`.

## [0.4.108] - 2026-11-18

### Fixed
- Attachment modifiers now change real shots, like Java's `AttachmentCacheProperty`. Before, only ADS time,
  inaccuracy, recoil and magazine size followed the installed attachments, while the refit diagram already showed
  the other values.
  - `rpm` changes the real fire rate on client and server: trigger cooldown, auto-fire cadence, reload and bolt
    gates, the synced shoot cooldown, the animation interval and Lua `getShootInterval`. Burst timing is unaffected
    and heat still scales the result.
  - `ammo_speed` changes bullet speed. `damage` is applied to every distance/damage pair, and `effective_range`
    moves the first damage band.
  - `head_shot` is floored at 0, `armor_ignore` is clamped to 0..1, `pierce` is rounded half up with a minimum of 1,
    and `knockback` is floored at 0.
  - An attachment's `movement_speed` (`base`, `aim`, `reload`) is added to the gun's and floored at 0, only when
    some installed attachment has the field.

### Changed
- A held gun now slows its holder by `0.015 x weight` of the base speed (Java `LivingEntitySpeedModifier`, modifier
  `2cb6f5ad-c6d2-9d29-4e84-0856acd47cdb`, multiply base). `weight_modifier` (or the deprecated `weight`) of the
  installed attachments counts. The modifier is removed when the gun is unselected or the mod is disabled. Heavy
  guns will feel slower than before.

## [0.4.107] - 2026-11-17

### Added
- Gun property diagram on the left of the refit screen (Java `GunPropertyDiagrams`): fire mode, ammo capacity,
  sprint time and the 16 attachment-modified stats, with the base value in white and the attachment change in
  green or red. The `S` button switches the fire mode when clicked (no key binding, like Java), and the hide/show
  button toggles the panel for the rest of the session. Adds the 26 Java `gui.tacz.gun_refit.property_diagrams.*`
  language keys.

## [0.4.106] - 2026-11-17

### Fixed
- Attachment modifier `function` scripts now run like Java `AttachmentScriptManager`. Before, a modifier with a
  script was skipped entirely. Now every modifier's arithmetic part (addend, percent, multiplier) is applied first,
  then each function runs in order with `x` = current value and `r` = default value, and writes `y`. A non-number
  `y`, a compile error or a runtime error keeps `x`. The source is lower-cased before compiling and only the base,
  table, string and math libraries are available (Lua 5.4 stands in for LuaJ). A script that runs over 1,000,000
  instructions is stopped. This changes real values for the 14 scripted attachments in the user's packs: ADS time,
  magazine, inaccuracy, recoil, muzzle flash scale and the attachment tooltip arrows.
- Known gap at the time: damage, rpm, bullet speed, pierce, knockback, armor ignore, head shot, effective range and
  weight attachment modifiers were not applied to real shots. Fixed in 0.4.108.

## [0.4.105] - 2026-11-17

### Added
- Data, NBT, protocol and server layer for attachment variants, slot adapters and laser colour (Java
  `CommonAttachmentVariantIndex`, `CommonSlotAdapterIndex`, `VariantHelper`, `SlotAdapterHelper`, `LaserColorUtil`).
  Gun packs now load `attachment_variants` and `slot_adapters` (index, data, display). The server accepts
  `SetVariant`, `SetAdapter` and `SetLaserColor` refit requests with the same guards as install and unload, and the
  install transaction honours the selected slot adapter. No screen buttons yet: they come in a later version.

### Changed
- Refit protocol revision 1 -> 2. The packet runtime id includes the revision, so a 0.4.105 client and a 0.4.104
  server (or the reverse) do not exchange refit packets; update client and server together.

## [0.4.104] - 2026-11-16

### Fixed
- Refit screen drawing: the 0.4.103 safety fallback (draw on every screen view when our own scene is not seen) fired in
  the first one-call statistics window while the screen was opening, and then stayed on, so the screen was still drawn
  about four times per frame and the translucent slot frames still looked opaque. The fallback now needs at least 30
  calls in a window without seeing the scene, and is re-evaluated every window.

## [0.4.103] - 2026-11-16

### Fixed
- Refit screen sprites looked more opaque than Java's. The screen was drawn on every screen view rendered while it was
  on top (about four times per frame in the 0.4.102 log), so the translucent slot frames stacked their alpha. It now
  draws only on the view of its own scene, once per frame. If its own scene is never seen for a second it falls back to
  the old behaviour and says so in the log (`[refit-render] ... drawAll=true`).

## [0.4.102] - 2026-11-16

### Changed
- Refit screen: the slot type name shown on hover no longer has a dark backing strip (Java draws plain text). The
  "nothing installable" note is removed because Java has no such line.
- Client log `[refit-render]` once per second while the screen is open: how many times the screen was drawn. Used to
  check whether the translucent slot sprites are drawn twice per frame.

## [0.4.101] - 2026-11-16

### Changed
- Refit screen tooltips show the full attachment tooltip (name, property changes, the Shift supported-guns list, pack
  name), the same lines the inventory tooltip builds, instead of only the item name. Holding Shift switches the list.
  Temporary stand-in: the box is self-drawn because the screen has no native tooltip control. A native refit screen and
  native tooltip box are recorded in the roadmap as deferred work.

## [0.4.100] - 2026-11-16

### Added
- Refit screen is laid out like Java's GunRefitScreen. The six slot squares (18 GUI units) sit in one row at the top right,
  the installable attachments form a column of 8 below them with up/down page arrows, and the Unload button appears under
  the selected slot. The opaque panel and the full-screen dim are gone: the screen is a transparent layer over the world.
  Slots, the unload button and the page arrows use the Java sprites; installed attachments and list entries show their
  item icon; hovering shows the slot type name or the item name.
- Four Java TACZ GUI textures are bundled unmodified under `resources/tacz/textures/gui/`: `refit_slot.png`,
  `refit_slot_icons.png`, `refit_unload.png`, `refit_turn_page.png` (Java TACZ assets are CC BY-NC-ND 4.0).
- Refit 3D view. While the screen is open the first-person gun blends over 0.25 s to the gun model's `refit_view` node (the
  middle of the view), the arms are hidden, and clicking a slot turns the gun to that slot's `refit_<type>_view` node
  (`refit_scope_view`, `refit_muzzle_view`, `refit_stock_view`, `refit_grip_view`, `refit_laser_view`,
  `refit_extended_mag_view`). A missing node keeps the idle placement. Hand-turn lag and camera-bone roll are suppressed
  while the view is active. With the screen closed the placement is unchanged (covered by a bit-identical test).
- Client command `/taczrefitview open|close|none|0..5` drives the 3D view without the screen, for diagnosis. Logs under
  `[refit-view]` appear only while the view is active.
- `src/model/RefitView.h` is the shared state between the screen and the renderer (port of Java's `RefitTransform`).

### Not yet
- The gun properties diagram on the left, variants, adapters, laser colour, and gating muzzle flash and shells while the
  view is open.

## [0.4.99] - 2026-11-15

### Added
- Refit screen (stage 7). `Z` (key `tacz_refit`) or `/tacz refit` opens a self-drawn screen for the held gun: the six
  attachment slots (scope, muzzle, stock, grip, laser, extended mag), the installable attachments from the inventory for
  the selected slot (8 per page, paged), and an Unload button per installed slot. Slots the gun does not allow are dimmed.
  It refuses to open without a held gun, for a spectator, for a locked gun, or while charging, and closes by itself if the
  held slot or gun changes. `Esc` closes it. Text comes from the language files (Java key names reused; new strings under
  `gui.tacz.refit.*`). Not in this version: 3D gun view, variants, adapters, laser colour, icons.
- Two optional packets, `RefitRequestPacket` (client to server) and `RefitResultPacket` (server to client), protocol
  revision 1. Install carries the inventory slot of the attachment; unload carries the attachment type. The server never
  trusts a client-claimed attachment type: it reuses the existing `/tacz attach` and `/tacz detach` transactions and their
  rules (lock, allow list, free slot, atomic commit with rollback). Each request runs once (forward-only sequence per
  player), is refused as stale if the held slot or gun id no longer matches, and always gets exactly one result.
  The screen never predicts an install; it redraws from the inventory the server syncs back, and a request with no reply
  after 3 seconds reports "no response". A server without the packet shows "not supported" and sends nothing.

## [0.4.98] - 2026-11-15

### Fixed
- Refit screen probe: after opening, `Esc` did not close the screen until the player switched to another Windows window
  and back (0.4.97 live test; `Z` and `/tacz refit` opened it correctly). The native dialog scene does not receive `Esc`
  as a close action, so the screen now handles `Esc` itself: it cancels the key event and schedules one scene pop
  (`ISceneStack::schedulePopScreen(1)`), once per open. `[refit-probe]` now logs every close with its reason.

## [0.4.97] - 2026-11-15

### Fixed
- Refit screen probe: `Z` did nothing and `tacz_refit` was missing from the key settings (0.4.96 live test; the three
  `UIScene` hooks and the scene itself were fine). LeviLamina's `KeyRegistry::getOrCreateKey` only queues the key; it
  reaches the key settings through LL hooks that run while the game initialises its key mappings, which happens before
  mods are enabled. The key is now registered in `TaczMod::load()`, as LL's loader runs it before `_InitComplete`.
  `[refit-probe]` logs the key at load and at enable (hasKey, registered key count) and every key-down.

### Added
- Client command `/tacz refit` opens the same screen without the key, so the screen can be tested on its own.

## [0.4.96] - 2026-11-15

### Added
- Refit screen probe (stage 7, not the final screen). `Z` (key `tacz_refit`, registered through LeviLamina's
  `KeyRegistry`, so it appears in the key settings and can be remapped) opens a self-drawn screen that proves
  cursor/input ownership, click coordinates, Esc exit and clean state. It shows a test button only; no attachments yet.
  The screen is a native common-dialog scene (`SceneFactory::createCommonDialogInfoScreen` pushed on the scene
  stack) drawn in `BeforeUIRenderEvent`, the same approach Lamium uses. Three typed hooks on `UIScene`
  (`$renderGameBehind`, `$onScreenExit`, `$onScreenEntrance`) only act on this scene; all other screens pass through.
  If any hook fails to install, the screen is refused and `[refit-probe] hooks ... code=` says why.

## [0.4.95] - 2026-11-15

### Fixed

- Restore the original per-group, zero-offset scope Mesh submissions as the default while retaining CPU clipping optimizations and exact comparisons with 0.4.85. The merged nonzero-range experiment that produced spikes and fragments in 0.4.87 is disabled by default; `/taczscope perf 1` explicitly enables it with a warning, and `perf 0` restores safe submissions. Per-second scope timing fields remain available. No new hooks or packets. See `docs/SCOPE-PERF-0.4.89.md` for evidence, remaining range-semantic uncertainty and in-game checks.

## [0.4.94] - 2026-11-15

### Fixed
- Arms still returned to the default skin on the second and later changing-room visits (0.4.93 live test:
  `reason=pixels-header-owner-mismatch`). A second identity check required the observed info's own image header
  to equal the local skin's header, which fails once the engine swaps the local skin object. The check is removed:
  pixels are copied from the local skin and validated against the local header (format, size, byte count, stable
  re-read). The info's header is now only logged as `storedImage=[... sameAsLocal=]`.

## [0.4.93] - 2026-11-15

### Fixed
- Arms returned to the default Steve/Alex skin after opening and closing the changing room. The 0.4.92
  diagnostic showed the cause: the engine replaces the local `SerializedSkinImpl` object and control block
  with the same skin id and sends no new `updateSkin`, so the strict object-pointer match failed with
  `object-differs`. Binding now matches by skin id (`skinBindingMatchesById`); several same-id observations
  still report `skin-association-ambiguous`. Pixels are copied from the local skin itself, so a same-id
  observation cannot change which pixels are drawn.
- `association=[...]` now also prints `objectChanged=` per observation.

## [0.4.92] - 2026-11-15

### Changed
- Skin association diagnostic. When no `updateSkin` observation binds to the local player's skin
  (`reason=skin-update-not-observed`), `[arm-skin]` and `/taczskin diag` now append
  `association=[local=[id object control] observations=N [info id object control gen miss] ...]`,
  where `miss` names the first differing part (`object-differs`, `control-differs`, `id-differs`, `id-empty`).
  Read-only: the binding decision itself is unchanged. Used to find why opening the changing room leaves the
  arms on the default skin.

## [0.4.91] - 2026-11-15

### Changed

- Arm skins now use a bounded, protected RGBA8 copy from SerializedSkinImpl::mSkinImage and the existing owned uploadTexture/TexturePtr path. Engine ClientTexture variant interpretation is removed from the source path. Keep classic metadata relaxation, geometry-first arm width and legacy/Persona fallbacks. Cache successful owned pixels until identity/revision/dirty changes; failures retry every 500ms. Deduplicate uploads by identity/epoch/hash, release replaced textures and expose pixels copy/upload/release diagnostics. Added pure rules, protected memory and allocation checks. Skin appearance, lifecycle behavior and the ≤0.30ms steady gun-and-arm target await real-game validation; see `docs/SKIN-PIXELS-0.4.91.md`.

## [0.4.90] - 2026-11-15

### Changed
- Skin handle diagnostic: `[arm-skin] ... handle=[...]` now also logs the raw first 64 bytes of the
  texture resource variant (`raw=`), the SDK `sizeof` of the variant, `mce::Texture` and the resolved
  resource pointer. Read-only, through the existing guarded copy. Used to find why `resourceKind=invalid`.

## [0.4.89] - 2026-11-15

### Added

- Skin color texture handle diagnostics now identify the first failed resource step: data ownership, descriptor/load state, outer block/tracker, variant, resolved block/tracker/resource and typed copy. Failure results retry at most once every 500ms for a stable identity/revision; successful metadata is cached while current native resources are revalidated for each draw. Existing metadata, arm width, lifetime and publication gates remain. The supplied texture-no-handle logs do not identify the failing internal gate; this release prepares runtime diagnosis and does not claim the binding is repaired. See `docs/SKIN-HANDLE-0.4.89.md` for evidence, SDK limitations and next steps.

### Fixed

- Remove repeated full skin metadata evaluation and diagnostic formatting from every held-gun draw. Cache by local owner identity and lifecycle revision, invalidate on update/destruction/world/dimension/resource/strict changes, borrow cached strings, and use nonblocking render locks. Add nested skin evaluation/metadata/protected-read/diagnostic/format/lock timing and work counters to `[gun-render]`, six policy tests and a standalone allocator interception check. Real-game FPS recovery and the ≤0.15ms gun-and-arm target remain unverified.

## [0.4.88] - 2026-11-14

### Fixed

- Preserve the 0.4.86 tooltip behavior after reverting the first native-box attempt: gun and ammo tooltips retain their original native path, while only attachments use the existing custom fallback. Add an observation-only typed HoverTextRenderer update hook with unconditional entry counts, explicit install return codes and per-window diagnostics. The previous update counter ran only after all matching/adoption guards and could not prove that the hook was never called. Native attachment layout remains unresolved pending reliable runtime evidence; see `docs/TOOLTIP-NATIVE-0.4.88.md`.

## [0.4.87] - 2026-11-14

### Fixed

- Classic arm skin metadata now logs each Persona/animation/geometry gate plus JSON type and size. Non-Persona classic names at supported square sizes may ignore nonempty geometry JSON; client `/taczskin strict 1` restores the JSON-empty gate (default 0). Logs show geometry-based arm width, including customslim with raw Wide. Persona, animation, legacy 64x32 and all identity/lifetime/GPU publication gates retain default-arm fallback. In-game validation remains pending; see `docs/SKIN-DIAG-0.4.87.md`.

## [0.4.86] - 2026-11-14

### Fixed

- First-person classic arm skin selection uses callback-observed ClientSkinInfoData instead of scanning the ECS registry. Adds an approved typed destructor observer, guarded memory snapshots, publication gates and bounded diagnostics. Supports 64/128 square classic skins and lowercase customslim; legacy 64x32, Persona, animation and custom geometry fall back to default arms. Runtime lifetime coverage and normal/deferred/RTX appearance remain pending in-game validation. See `docs/SKIN-ARMS-0.4.86.md`.

## [0.4.85] - 2026-11-14

### Added

- ACOG scope lens V1/V2: CPU homogeneous polygon clipping removes scope-body geometry inside the actual ocular footprint, preserves a flat black hip-fire lens, and opens the Java eye-box during ADS so the existing magnified world remains visible. Gun triangles are excluded from the window; ocular0 physical geometry and ocular_ring are preserved. ADS placement uses scope_pos + scope_view. Both render paths use cached rigid groups plus dynamic clipped fragments through existing Mesh/Tessellator calls. Other attachments retain their previous path. No new hooks or packets; reticles and experimental optical effects are deferred. See `docs/SCOPE-LENS-V1V2-0.4.85.md` for backend and in-game validation limits.

## [0.4.83] - 2026-11-14

### Added

- Installed attachment effects: extended magazine capacity and ammo return/refill on exchange; first scope zoom and model FOV; silencer muzzle flash suppression and explicit flash scale; static ADS time, recoil and inaccuracy modifiers. Reuses existing hooks and packets. No-attachment values are preserved; builtin scopes, zoom switching, stencil lenses, modifier scripts and silenced sound remain deferred. See `docs/ATTACHMENT-EFFECTS-0.4.83.md` for Java rules, offline checks and pending in-game validation.

## [0.4.82] - 2026-11-14

### Changed

- Attachment tooltip now lets the native hover renderer lay out and paint the box: the Shift variant is swapped into the cached source text and the cached layout is cleared, so the native border is used. If the native renderer does not re-layout, it falls back to the 0.4.81 self-drawn box once, with a warning. `/tacztooltip mode <1|0>` switches native or self-drawn box for comparison.

## [0.4.81] - 2026-11-14

### Fixed

- Client tooltip diagnostics command renamed to `/tacztooltip diag <seconds>`; the 0.4.79 `/tacz tooltipdiag` was rejected by the client parser because the server owns the `tacz` command tree.
- Self-drawn attachment tooltip now draws a purple border like the native tooltip box.

## [0.4.80] - 2026-11-14

### Added

- Render installed scope, muzzle, stock, grip, laser and extended magazine models on
  the local first-person gun using its animated attachment locators and existing
  normal/deferred/RTX draw paths. Switch default bones, scope mounts, handguards and
  magazine appearance; keep ammo capacity unchanged. Missing assets warn once and
  draw no replacement. No new hooks or packets.
- Offline attachment reading, resolution, visibility and matrix tests; see
  `docs/ATTACHMENT-RENDER-0.4.80.md`. Scope lens/stencil/ADS changes and in-game
  backend acceptance remain pending.

## [0.4.79] - 2026-11-14

### Fixed

- Attachment tooltips select Shift text at the existing hover render hook, with
  matching text/background measurement and foreground physical key polling.
  Show up to 16 supported gun names plus the omitted count.
- Default-off client `/tacz tooltipdiag <seconds>` (0..60, at most 64 lines)
  records generation/render/font counts, Shift and control identity. Runtime
  cache cadence and inventory/cursor appearance still need in-game verification;
  see `docs/ATTACHMENT-SHIFT-0.4.79.md`.

## [0.4.78] - 2026-11-14

### Added
- Table-driven Java tracer geometry comparison and opt-in client `/taczammo tracerdiag N`
  (up to 16 new tracers, first submitted frame then every five render frames, six lines per bullet).
  Logs speed, owner distances, beam geometry, first-person lock, fallback and tick-normalized displacement.
- Chinese source analysis and two-layer appearance assessment in `docs/TRACER-LENGTH-0.4.78.md`.
  Java outer length equals our unit box length; no proven factor-of-two error, so beam math and appearance stay unchanged.

## [0.4.77] - 2026-11-14

### Added

- Java attachment tooltip zoom, static modifier summaries and Shift support-gun
  names using the existing input path. Remove the extra attachment-type line.
- `/tacz attach <slot>` and `/tacz detach <type>` connect the 0.4.76 rules to
  complete native item-stack NBT, force-balanced two-slot writes, rollback and
  tracked inventory synchronization. Extended magazines do not change capacity.
  See `docs/ATTACHMENT-INSTALL-0.4.77.md`; in-game verification pending.

## [0.4.76] - 2026-11-14

### Added

- Game-independent attachment allow rules with bounded recursive tags, complete
  typed item-stack install/unload callbacks, attachment locks and inventory exchange
  decisions, with offline tests. No commands, packets, renderer or loader integration.
  See `docs/ATTACHMENT-RULES-0.4.76.md`.

## [0.4.75] - 2026-11-14

### Added

- Load attachment index/data/display and raw allow-attachment tag lists, preserving
  modifier JSON without evaluating properties. Add `/tacz give attachment <id>`
  with AttachmentId NBT, localized names, existing slot icons and basic tooltips.
  See `docs/ATTACHMENT-DATA-0.4.75.md`; in-game verification pending.

## [0.4.74] - 2026-11-14

### Reverted

- Reverted 0.4.73 (classic arm skin binding). On hi2 the first-person arm draw crashed
  with an access violation in `findRenderSkinTexture` while reading an engine `ClientSkin`
  registry entry (`SkinTextureSource.cpp:267`). Arms use the default Steve/Alex model again.
  The code is kept on branch `shelved-skin-bind-0.4.73`; see `docs/SKIN-BIND-0.4.73.md`.

## [0.4.72] - 2026-11-14

### Added

- Client `/taczskin probe`: one read-only `ThreadOwner::mObject` content snapshot
  for local and player-list skins, with independent field and memory validation.
  See `docs/SKIN-PROBE-0.4.72.md`. Rendering and texture binding remain unchanged.

### Changed

- `/taczskin threads` no longer reads removed ThreadOwner thread members;
  legacy marker fields now report `removed-by-0.4.72`.

## [0.4.71] - 2026-11-14

### Added

- First-person tracer beams with a per-bullet muzzle/camera snapshot, Java 1.2.0
  lateral FOV compensation and linear offset convergence over 50 blocks.
  Client `/taczammo tracerfp 0|1` defaults to enabled. Live verification pending;
  see `docs/TRACER-FP-0.4.71.md`.

## [0.4.70] - 2026-11-14

### Added

- Client `/taczskin threads` takes one read-only local/player-list skin owner thread
  snapshot on demand. Disabled by default; reads no skin object/image/geometry content,
  adds no hooks or per-frame work, and leaves rendering unchanged.
  See `docs/SKIN-THREADS-0.4.70.md`.

## [0.4.69] - 2026-11-14

### Added

- Tracer ammo step 1: Java per-entity/per-pellet interval counting, a backward-compatible
  `tracer` boolean in the existing v1 ammo companion JSON, and coloured full-light beam
  submissions through the existing moving-block render path. Client-only
  `/taczammo tracerforce 0|1` aids verification. Own first-person beams await muzzle
  offset integration; transparency/glow and all three backends await live testing.
  See `docs/TRACER-0.4.69.md`.

## [0.4.68] - 2026-11-13

### Changed

- Build against LeviLamina 26.60.7 (was 26.60.3). The ItemDescriptor move-constructor
  overlay is still required and is rechecked against 26.60.7. Upstream 26.60.4 to
  26.60.7 fix client exit crashes and the client ServerInstance lifecycle; no
  TACZ source changes.

## [0.4.67] - 2026-11-13

### Fixed

- Accept unquoted namespaced IDs in `/tacz give ammo <ammoId> [count]` through
  a RawText tail parser; preserve quoted IDs, default count 1, the 1..2304 limit
  and Unknown ammo id checks. BDS acceptance is pending. See `docs/GIVE-AMMO-ID-0.4.67.md`.

## [0.4.66] - 2026-11-13

### Added

- OP `/tacz dummy <target> <amount>` and `/tacz hide_tooltip_part <target> <mask>`:
  edit living targets' main-hand guns, preserve other NBT, report affected counts,
  and reuse existing inventory synchronization. Nonnegative Java int limits apply;
  setting DummyAmmo does not clamp to MaxDummyAmmo. See `docs/ADMIN-COMMANDS-0.4.66.md`.

## [0.4.65] - 2026-11-13

### Added

- Opt-in C-key crawl intent channel and server flag executor (`/taczcrawl intent`),
  disabled by default, with toggle/hold controls, server checks and bounded logs.
  Flag persistence, collision box and eye height require live validation. See `docs/CRAWL-INTENT-0.4.65.md`.

## [0.4.64] - 2026-11-13

### Changed

- Make the C-key crawl trial observable with independent bounded event logs,
  command feedback, 90-second probe windows and specific no-injection reasons.
  Injection decisions and gameplay behavior are unchanged. See `docs/CRAWL-TRIAL-0.4.64.md`.

## [0.4.63] - 2026-11-13

### Added

- Opt-in C-key crawl injection behavior trial (`/taczcrawl try`), disabled by default;
  single/sustained native AuthInput requests and crawlprobe verdicts. This is a
  behavior experiment without product crawl controls. See `docs/CRAWL-TRIAL-0.4.63.md`.

## [0.4.62] - 2026-11-13

### Fixed

- Switching from an empty-hand mouse hold to a gun now feeds vanilla one release
  and transfers the held button to TACZ ADS/fire. Synthetic releases preserve
  physical input and swallowed-release pairing. Client `/taczinput handoff 0`
  restores 0.4.61 behavior (default 1). See `docs/INPUT-HANDOFF-0.4.62.md`.

## [0.4.61] - 2026-11-13

### Fixed

- Mouse release is now swallowed only when its press was swallowed. Pressing right
  (or left) with empty hands and switching to a gun before releasing no longer leaves
  vanilla holding the button, which made trapdoors toggle repeatedly.
  See `docs/INPUT-SWALLOW-0.4.61.md`.

## [0.4.60] - 2026-11-11

### Added

- M4: V-key stock bash now plays the first-person `bayonet_stock`/`bayonet_push` animation
  input and the `melee_stock`/`melee_push` sound at local key accept, like Java.
  Third-person/other-player animation is deferred to the third-person animation stage.

## [0.4.59] - 2026-11-10

### Added

- Opt-in read-only per-target melee diagnostics with first failing geometry/LOS
  stage, raw rotation, bounded logs and a Python summary. No changes to melee
  decisions, damage or knockback. See `docs/MELEE-DIAG-0.4.59.md`.

## [0.4.58] - 2026-11-09

### Added

- Opt-in read-only crawlprobe diagnostics for native crawl inputs, flags,
  clearance, actions and geometry, with bounded independent client/server
  windows and a Python timeline summary. C still has no crawl behavior.
  See `docs/CRAWL-PROBE-0.4.58.md`; live evidence remains pending.

## [0.4.57] - 2026-11-09

### Added

- V-key stock bash using gun-body melee data, server preparation ticks, cooldown,
  multi-target cone/LOS, normal damage and Java-style knockback with owner motion.
- Optional `MeleeRequestPacket` / `MeleeActionPacket`, bounded codecs, replay
  protection and world-scoped owner results. Configurable `meleeKey` in aim.json.
- `/tacz rdebug meleeenable 1|0` (default 1) and `meleediag 1|0` (default 0).
  Animation/sounds and attachment sources remain M4/M5; live acceptance is pending.
  See `docs/MELEE-STOCK-0.4.57.md`.

## [0.4.56] - 2026-11-09

### Changed

- Pump all server script tasks twice per tick, matching Java START + END call
  count. The second checkpoint follows charge processing and precedes publication.
  See `docs/TASK-PUMP-0.4.56.md`; live acceptance is pending.

### Added

- Server `/tacz rdebug taskpump 1|2` switch (default 2; no argument reports the
  current mode), diagnostic `pump_mode` and per-mode timing comparisons.

## [0.4.55] - 2026-11-08

### Added

- Opt-in read-only server `rdebug scripttaskdiag 1|0` timing diagnostics (64 lines
  per shoot chain), nested trident scheduler phase models and a Python log summary.
  Scheduler behavior and the accepted one-pump-per-tick contract are unchanged.
  See `docs/SCRIPT-TASK-DIAG-0.4.55.md`; in-game timing capture remains pending.

## [0.4.54] - 2026-11-08

### Fixed

- Use configured bullet knockback strength, resistance and Java velocity recurrence
  for all guns; explicitly notify player victims. Add `rdebug bulletknockback 0|1`
  (default 1) for comparison with 0.4.53 and bounded velocity diagnostics.
- Match Java bullet candidate bounds and AABB edge/endpoint tests. Speed and life
  already agree; retain the accepted once-per-tick scheduler and document offline
  phase differences, including trident delays. In-game acceptance remains pending.
  See `docs/MELEE-BLADE-FIX-0.4.54.md`.

## [0.4.53] - 2026-11-08

### Fixed

- Show localized unload refusals above the hotbar on the action bar, matching Java.
  Fall back to chat if the client, current player or GUI data is unavailable.

## [0.4.52] - 2026-11-08

- Support server GunLogic `calcSpread` for each actual cycle's zero-based pellet,
  using Java local vector offsets, protected dispatch and shared instruction limits.
  Preserve blade shoot/tick_heat/async timing and normal shotgun fallback. Six installed
  melee items remain pending in-game acceptance; V-key melee is not connected.
  See `docs/MELEE-BLADE-0.4.52.md`.

## [0.4.51] - 2026-11-08

- Add typed Java melee data and pure source, cooldown, preparation and geometry rules.
  No input, packet or native damage entry; see `docs/MELEE-RULES-0.4.51.md`.

## [0.4.50] - 2026-11-08

### Added

- Connect active ammo unload with configurable Alt+R, both Alt keys, exclusive R
  dispatch, a real 250ms action lock, localized refusals and owner-only result audio.
- Promote the verified inventory listener to a permanent slot revision observer;
  bind server scopes to inventory/life/dimension/selection and invalidate on external
  writes immediately. Keep invwatch diagnostics optional on the same binding.
- Install both unload packet handlers with bounded codecs, sequence ledger and
  world-scoped result inbox. Keep the action packets optional; shooter schema 5
  explicitly rejects old scope-incompatible peers. Result revision 2 adds removed.
- Reuse balanced inventory insertion and overflow drops, partial accepted amounts,
  creative no-return and Java Dummy truncation. No new native hooks or LL symbols.
  Runtime acceptance checklist: `docs/UNLOAD-ENTRY-0.4.50.md`.

## [0.4.49] - 2026-11-08

### Fixed

- Recoil push being swallowed on Bedrock clients: 0.4.48 diagnostics confirmed
  server velocity changed while the owner send observer saw no motion packet.
  Keep the same total velocity and explicitly send vanilla SetActorMotion to its
  owner, using the engine packet factory and input/replay tick. Skip IfNeeded on
  this path; `/tacz rdebug recoilmotionpacket 0` restores 0.4.48 for A/B testing.
  Client prediction and delayed native duplicates still require in-game acceptance.
  See `docs/RECOIL-MOTION-PACKET-0.4.49.md`.

## [0.4.48] - 2026-11-08

### Added

- Default-off read-only recoil motion synchronization diagnostics: server
  `/tacz rdebug recoilsync 1|0` and local client `/taczrecoil diag 0|1|status`.
  Reuse existing send/frame/input/tick observers with bounded windows, motion
  readbacks, authority snapshots and zero-displacement heartbeats. No new hooks,
  packets or changes to recoil application. See `docs/RECOIL-SYNC-DIAG-0.4.48.md`.

## [0.4.47] - 2026-11-08

### Added

- Clamp mouse pitch while holding a gun in native crawl, after existing ADS
  sensitivity scaling, with default limits of 45 degrees up and 30 down. An
  already-outside view can recover inward without snapping. Unarmed/swimming
  input and scoped programmatic camera recoil retain their existing paths.
- Extend the existing turn hook without requiring a valid ADS FOV base for the
  crawl constraint. Add sanitized `crawlPitchUp` / `crawlPitchDown` fields to
  the existing local `config/aim.json`; no new hook, symbols or network packets.
  Synthetic coverage and pending runtime acceptance: `docs/CRAWL-PITCH-0.4.47.md`.

## [0.4.46] - 2026-11-08

### Added

- Default-off, read-only server Inventory content watcher (`/tacz rdebug invwatch 1|0`,
  `dump`), per-slot shadow revisions, bounded server logs and nested thread-local
  mod-write labels. Built into BDS and integrated-server variants; active unload
  remains blocked pending runtime identity and lifetime evidence. See `docs/INVWATCH-0.4.46.md`.

## [0.4.45] - 2026-11-08

### Added

- Parse Java 1.2.0 gun-body `recoil_push`, select air/crawl/sneak/ground strength,
  apply projectile scaling and both [0,4] clamps; reject non-finite data once per file.
- Push players once per successful cycle after ammo/heat, before pellets, sharing
  the same unspread round aim/input snapshot with ballistics. Add to native total
  velocity via `lerpMotion` and `sendMotionPacketIfNeeded`; skip passengers.
- Default-off `/tacz rdebug recoilpush 1` records push and three following server
  ticks with motion and authoritative position displacement. Integrated client
  records local position changes in the existing frame callback; no client impulse.
- Synthetic rules/VM regressions and read-only M107/M95 data checks. **Motion
  application awaits in-game prediction validation**; no new hooks, symbols or packets.
  Attachment recoil-push replacement is deferred to stage 7, including default-pack
  `ammo_mod_overpressure_recoil_data` / `db_short`. See `docs/RECOIL-PUSH-0.4.45.md`.

## [0.4.44] - 2026-11-08

### Fixed

- Fix the BDS connection rejection in **0.4.42 and 0.4.43** reporting
  `This server needs mods on the client that handle: ["tacz::net::UnloadResultPacket"]`.
  Inheriting LL `PacketBase` automatically registered the preparatory unload packets;
  `Optional` defaulted to false despite neither packet having a receiving handler.
  Mark both unload packets optional until the active entry and both handlers are
  connected; do not add placeholder handlers or change protocol fields/revision.
- Add SDK-backed compile-time packet contracts and a build-independent handler audit:
  `python scripts/check-packet-handlers.py`. All 22 packet types reviewed; no other
  required packet lacks a receiving handler. Evidence and runtime acceptance:
  `docs/UNLOAD-PACKET-OPTIONAL-0.4.44.md`.

## [0.4.43] - 2026-11-08

### Added

- Read native crawl (crawling and not swimming) for Lua `isCrawl`, slow movement
  classification, preparation-time LIE spread and per-shot camera recoil multiplier
  (default .5, Taurus 943 .75). Fully ADS retains priority; heat and received-input
  displacement sampling remain unchanged. Existing recoil tails are not rescaled.
- No new hooks, symbols, packets, C-key control, pitch clamp or recoil push.
  Synthetic tests and runtime acceptance: `docs/CRAWL-NATIVE-0.4.43.md`.

## [0.4.42] - 2026-11-08

### Added

- Preparatory bounded unload request/result codecs and distinct, automatically registered
  C-to-S / S-to-C packet types (incorrectly described as unregistered before 0.4.44);
  pure idempotency ledger, stale-result matcher and
  Java local/server eligibility gates with offline regression coverage.
- **Active entry intentionally NOT connected:** existing selection observation
  cannot prove same-slot same-ID stack replacement invalidation. No unload input,
  execution handler, result inbox or sound is enabled; awaiting identity-observer
  decision. See `docs/UNLOAD-ACTIVE-0.4.42.md` for evidence, candidates and deferred
  acceptance plan. No new native hooks, RVAs or LL symbols.

## [0.4.41] - 2026-11-08

### Added

- Java 1.2.0 ammo-unload eligibility, `allow_ammo_unload` parsing and actual Lua
  `unload_ammo` capability/dispatch. Missing callbacks use the existing settlement
  API; callback errors never retry default settlement. No input or unload packets.
- Versioned held-gun capability snapshot (shooter protocol revision 4), including
  server callback knowledge for clients without Lua. Existing keys retain order,
  defaults and semantics; revision 3 peers are explicitly rejected.
- Read-only default-pack and synthetic regressions; Java Dummy overflow truncation
  retained by user decision. Native partial-return failures leave remaining ammo
  loaded. See `docs/UNLOAD-RULES-0.4.41.md` for differences and validation limits.

## [0.4.40] - 2026-11-08

### Added

- TACZ 1.2.0 `heat.inventory_cooling_per_tick` (default 0): server-authoritative
  linear cooling for guns in the player's backpack, unselected hotbar and offhand.
  Main-hand cooling keeps its existing delay/script path; inventory cooling unlocks
  at zero and ignores non-positive/non-finite rates, matching Java.
- Reuse the existing server level tick, item heat NBT, balanced inventory writes
  and native offhand synchronization. No new hooks, symbols or network packets.
  Synthetic Java timeline and selection-boundary regressions; runtime acceptance
  steps and limits: `docs/INVENTORY-COOLING-0.4.40.md`.

## [0.4.39] - 2026-11-07

### Fixed

- Freeze the native hip world FOV during ADS so movement slowdown no longer
  compounds `iron_zoom` (measured PKM: 1.8186× becomes 1.33×). Preserve native
  hip FOV and hand back smoothly after release, with a bounded recovery timeout.
- Use the same corrected base for mouse sensitivity and Java 1.2.0's Expo
  synced magnification progress; keep the extra sensitivity multiplier linear.
- Retain 0.4.38 diagnostics with `frozenBase` in ADS samples. Synthetic regression
  coverage and acceptance steps: `docs/ADS-WORLD-BASE-0.4.39.md`.

## [0.4.38] - 2026-11-07

### Added

- 仅诊断：opt-in `/tacz rdebug adsfov 1` records hip/ADS native and returned
  world FOV for both `variable` values, bounded call counts, stable endpoint
  samples and world effects-pass projection scales/vertical/horizontal FOV.
  Reuse the existing typed hooks; no gameplay, FOV values, hooks, symbols or
  packets changed. Instructions and interpretation limits:
  `docs/ADS-FOV-DIAG-0.4.38.md`.

## [0.4.37] - 2026-11-07

### Added / Fixed

- Apply author `model_fov` to hip-fire projection (default 70°, non-positive values
  fall back to 70°). PKM's 60° model projection no longer follows the native hand FOV.
- Load JSONC ADS presets from `assets/<ns>/ads_presets/*.json`, with built-in
  `tacz:legacy` fallback, per-gun `ads_path` / `ads_fov`, all 26 Java easing curves
  and camelCase aliases. Position uses smoothed aim progress; model and world FOV
  use raw progress, independently smoothed unless `smooth: false`.
- Legacy position matches 0.4.36 at 0, .1, …, 1. Legacy FOV deliberately follows
  Java 1.2.0 Expo instead of the old port's linear target; hip/ADS endpoints stay
  unchanged for old default-pack guns at native 70°. Inline `ads_fov` replaces the
  entire preset FOV group, matching Java; missing world uses Expo with smoothing.
- Preserve local precision rebasing, common gun/arms/effects projection and actual
  smoothed muzzle FOV publication. No new hooks, symbols, depth-state changes,
  network changes or gun-pack edits. Runtime acceptance remains pending;
  see `docs/ADS-PRESET-0.4.37.md`.

## [0.4.36] - 2026-11-07

### Fixed

- Preserve AK-12 receiver and PKM drum surface gaps in simulated half-float
  position uploads. Choose binary-grid local frames by measured error benefit,
  and split residual overlapping thin planes into ordered precision domains.
  Bone transforms compensate exactly in real arithmetic; no source model,
  depth state, SDK layout or hook changes. Runtime acceptance remains pending.
- Add production-loader gap reproductions and ordered geometry, UV subdivision,
  bone compensation and half-error audits of all 54 / 70 default-pack guns.
  Draw-count costs and runtime checklist: `docs/ZFIGHT-FIX-0.4.36.md`.

## [0.4.35] - 2026-11-07

### Fixed

- Retain trigger release events between rendered frames so a quick release/repress
  rearms semi-auto charged reload interruption. Apply Java's semi success guard
  to synced ready grants without changing server charge authorization.
- Native sprint intent now requests the existing cancel-reload packet before the
  processed sprint state can hide it. Keep feeding sprint suppression and the
  shared once-per-client-tick cancel gate; scripts decide interruption behavior.
- Match Java's infinite reload reserve checks in the Lua API. Exercise actual
  TACZ 1.2.0 Taurus 943 and M1014 scripts, reload completion, interruption and ammo
  conservation. Runtime cause confirmation and acceptance remain pending:
  `docs/COMPAT-120-C-0.4.35.md`.

## [0.4.34] - 2026-11-07

### Fixed

- Charged triggers can interrupt round-by-round reloads before receiving a ready
  grant, matching TACZ 1.2.0's rejected-charge cancellation path. HOLD presses are
  included; successful semi-auto held presses and the once-per-client-tick cancel
  gate remain unchanged. No shot is sent without the existing server grant.
- Add synthetic regression coverage for input decisions, tick gating, stale grants,
  reload decay and authoritative post-cancel charging. Java comparison, retained
  differences and runtime checklist: `docs/COMPAT-120-B-0.4.34.md`.
- Reserve 0.4.33 for the independent compat-120-a batch; this batch does not include it.

## [0.4.33] - 2026-11-07

### Added

- TACZ 1.2.0 Lua `getBoltByInt` and server-only `unloadAmmo(barrel, amount)`;
  preserve chamber/open-bolt, inventory-feed, virtual reserve and creative rules.
  Physical returns reuse balanced `giveAmmo` insertion then overflow drops, with
  failed native returns left loaded. No unload keybind, packet or new hook.
- Gun-display sound objects with optional volume/pitch overrides and bounded
  uniform random ranges. Legacy sound strings retain their exact playback path;
  Minecraft sound-event IDs parse but are not mapped to Bedrock events.

### Fixed

- Constraint rotation/translation coefficients now take absolute values before
  max blending (Blockbench 5 / TACZ 1.2.0). Nonnegative legacy data is unchanged;
  negative legacy coefficients intentionally adopt the new semantics.
- Add actual 1.2 default Lua fixtures, unload conservation, sound-object and
  constraint regressions; retain the frozen legacy state-machine fallback.
  Scope, Java evidence and pending runtime acceptance: `docs/COMPAT-120-A-0.4.33.md`.

## [0.4.32] - 2026-11-07

### Added

- Inventory-fed shooting for Minigun and `sfms:tb23`: authoritative slot-order
  reserve consumption, virtual `DummyAmmo` precedence, creative reserve bypass,
  and open/closed/manual chamber rules. Client prechecks, HUD and animation views
  read the native synced inventory; existing balanced inventory synchronization
  and stack-limit protection remain in use.
- Register Lua `reduceAmmoOnce`; connect existing inventory ammo APIs to virtual
  reserves and expose read-only `useDummyAmmo`/`getDummyAmmoAmount` convenience
  accessors. No dummy command, new hook, packet, RVA or heat coupling.
- Synthetic inventory/bolt/HUD/Lua tests and Java behavior comparison with manual
  acceptance checklist in `docs/INVENTORY-AMMO-0.4.32.md`. Runtime acceptance pending;
  parallel 0.4.29–0.4.31 mechanics are not included in this branch.

## [0.4.31] - 2026-11-07

### Added - charged triggers (pending runtime acceptance)

- Parse per-fire-mode charging and implement AUTO/HOLD/DELAY on the authoritative
  server tick, including thresholds, decay, fire consumption, cooldown and the
  successful semi-auto press latch.
- Add required Server-side ChargeInputPacket; synchronize charge/grants through
  SyncedShooterData, with scope isolation and one-shot consumption. Version the
  modified Shoot/SyncedShooterData packets to reject incompatible old peers.
- Connect four animation inputs and five Java data Lua APIs; clear charging at
  world/menu/life/dimension/selection/reload boundaries through existing adapters.
- Add synthetic state/codec/Lua/animation and reference revolver tests. Document
  Java comparison, parallel heat/inventory merge points and runtime checks in
  docs/CHARGE-0.4.31.md. No new native hooks or symbol requests.
- Full tacz-tests: 505 cases / 1,330,376 assertions, zero failures or skips.
- Server then client Release build successfully with zero missing symbols on both
  sides; stage DLL/PDB/manifests/packs and SHA256SUMS, retain client configuration.

## [0.4.30] - 2026-11-07

### Added - authoritative gun heat (live acceptance pending)

- Implement TACZ heat per successful round, total-elapsed tick cooling with normal
  and overheat delays, overheat trigger lock until zero, persistent HeatAmount /
  OverHeated item NBT, heat RPM and preparation-time inaccuracy multipliers.
- Provide heat Lua APIs and strict handle_shoot_heat / tick_heat overrides with
  default fallback only for nil; retain mutations before script errors. Extend
  existing shooter sync (codec/LL packet revision 2) with heat/lock/held identity;
  wire real animation inputs and heat HUD with percentage and blinking lock.
- Add synthetic state-machine, timing, Lua, sync, lifecycle, animation and HUD
  coverage. Split heat from inventory-direct feed in ROADMAP; the latter remains
  independent work. See docs/HEAT-0.4.30.md for Java parity and manual checks.
- No new hook, RVA, deployment, game launch or LL symbol request. Version 0.4.29
  is reserved for the parallel explosion task.
- Server Release then client Release link successfully, zero missing symbols on
  both; 506 cases / 1,330,302 assertions pass. Stage both variants and packs in
  mech-heat-artifacts; final configuration is client Release. Runtime acceptance
  remains pending, including Minigun after the independent inventory-feed merge.

## [0.4.29] - 2026-11-07

### Added - server-authoritative explosive ammunition (pending runtime acceptance)

- Explosive rounds detonate on the first entity or uncancelled block hit, or at
  their launch-time fuse; preserve Java's countdown ordering, lifetime expiry,
  direct bullet damage and single-target pierce rule. Cancelled block events
  continue flight without effects, discard or resetting the fuse. No bullet holes.
- Apply Java's fifteen-ray visibility/minimum-distance damage falloff and separate
  radial impulse, including blast protection. Include shooter/nearby players;
  native EntityExplosion hurt handles armour, immunity and PvP rules.
- Use the SDK ExplodeComponent MCAPI with zero native damage/knockback scaling for
  native visuals and pack-controlled block destruction (Java defaults: destruction
  allowed, fire disabled). Execute after releasing bullet mutex; add no hooks.
- Add synthetic falloff, obstruction, impulse, fuse and pierce tests; synchronize
  release/BP/RP versions. Server then client Release pass with zero missing symbols;
  499 test cases / 1,330,659 assertions pass. Stage DLL/PDB/manifests/packs and
  hashes, retain client Release configuration. See docs/EXPLOSION-0.4.29.md for API
  evidence, differences and the required client/BDS acceptance matrix. No deployment.

## [0.4.28] - 2026-11-06

### Fixed - cursor-held gun and ammo icons on 26.60

- User's hi2 cursor-diag-v1 results (23:36–23:38) established that selected slot
  stays [-1] while cursor_items[0] contains the correct NBT identity. Remove the
  selected-slot equality gate. Require a cursor-specific control, container
  controller and nonempty local cursor group/source; source id+aux must match
  both renderer and group, and both full identities must agree. Conflicts fail
  closed without another slot fallback; retain world/owner and ambiguity guards.
- Remove cursor-diag-v1 probes/ancestor/slot logging; retain one deduplicated
  [item-icons] cursor resolution message, capped at 16 states per world. Keep
  existing hooks and flying ABI. Add four cursor gate regression cases; update
  sampling tests for the reduced quota and release manifests to 0.4.28.
- Record native block projectile callbacks as deferred in ROADMAP; TargetBlock's
  component gate remains unresolved. No gameplay change for block hits.
- Server then client Release link with zero missing symbols; 493 test cases /
  1,330,084 assertions pass. Stage both 0.4.28 variants and packs, retain client
  Release configuration. Fix build remains pending user runtime verification.

## Unreleased investigation - 2026-11-06

- Stop native block projectile-hit integration at the requested compatibility
  gate: TargetBlock requires ProjectileComponent hit data or the fireworks actor
  type; the current tacz:bullet definition/spawn path supplies neither. Record
  SDK-compiled component hashes/layout assertions and native signal/owner evidence
  in docs/PROJECTILE-BLOCK-26.60.md. No gameplay change, version bump or new DLL;
  this documents a blocker, not a completed 0.4.28 feature.

## Unreleased diagnostics - 2026-11-06

- Add bounded cursor icon tracing to existing update/render/flying hooks on LL
  26.60.3. Log full control ancestors, actual branch/gates, selected/cursor slots,
  cursor group/NBT, visual matching and a read-only controller probe. Resolution
  and drawing guards stay unchanged. This is a 0.4.27 diagnostic build, not a
  verified fix or a 0.4.28 release; runtime evidence is still required. See
  docs/CURSOR-26.60-DIAG.md for user steps. Two synthetic tests cover independent
  sampling quotas and world/release reset. User accepted 0.4.27 player hits.

## [0.4.27] - 2026-11-06

### Fixed - include players in bullet entity candidates

- Merge same-dimension players whose AABB intersects the existing bullet scan box
  with BlockSource's chunk-entity candidates, deduplicated by pointer before the
  existing target exclusions, displacement hitbox, clip and headshot calculation.
  The synchronous forEachPlayer callback takes no extra locks under bullet mutex.
- LL v26.51.9 and v26.60.3 have identical getEntities implementations: only
  chunk->mEntities are scanned, not the level player list. This is a pre-existing
  omission in dev 5123dba too, not a 26.60 regression. No dev backport performed.
- Preserve damage/native hurt, PvP/gamerules, block collision and packet protocol.
  Player DisplacementHistory PRE samples already existed and now reach the same
  candidate hit calculation. Keep the server target-block ID workaround unchanged.
- Add 3 synthetic tests for merging, duplicate/empty sources, the reported player
  segment and prior player displacement. 487 cases / 1,330,052 assertions pass;
  server then client Release link with zero missing symbols. Stage version 0.4.27
  DLL/PDB/manifests and BP/RP; no deployment or game/BDS operation. Runtime player
  hit, native PvP damage and simulated-player acceptance still need user retest.

## [0.4.26] - 2026-11-06

### Changed - 26.60.3 compatibility work (both variants linked, not released)

- Target LeviLamina 26.60.3 / Minecraft 1.26.60; server packages install under
  `mods/tacz/`, matching the client. No deployment or game/BDS operation performed.
- Fix LL 26.60 packet handshake declarations after 5990eec was rejected on BDS:
  all 19 packets now declare their receiving Side (10 Server, 9 Client, none Both).
  Only DebugAction/DebugAck/HitDiagnostic/HoleDiagnostic/AnimationDebug are Optional;
  all 14 gameplay packets remain required. Packet IDs, versions and serialization
  are unchanged. Compile all 19 real-type Side/Optional assertions in both Release
  variants; rebuild/stage both platforms with zero missing symbols and passing
  logic tests. Runtime reconnection with both updated DLLs still needs user retest.
- Adapt packet handlers to the new PacketSide parameter, shared attribute modifiers,
  inherited resource loading, HUD text overloads, cursor item state and font handles.
  Preserve existing hooks, secondary-base handling and menu/world lifetime guards.
- Verify ClientSkin's actual SDK size as 384 bytes (skin info 328), rather than
  carrying the previous 352-byte assertion. Keep the skin owner-thread guard.
- Use optional texture pointers instead of the unavailable default constructor.
  A 26.60.3-only, generated local header overlay supplies a defaulted descriptor
  move constructor; it does not patch the shared SDK cache or call guessed symbols.
- Preserve the user's symbol_missing rule; scope it to the mod target because its
  LL link-rule ordering is not valid for standalone unit-test/tool targets.
- Both Release variants compile and link with zero missing symbols. By user
  decision, server `holeTarget()` temporarily compares `block.getTypeName()` with
  `minecraft:target`, avoiding LL 26.60.3's missing TargetBlock MCAPI vftable export;
  client keeps the existing vftable check. Restore the server vftable check once
  LL exports it and server linking is verified; the user will report the export.
  Stage both DLL/PDB/manifests and BP/RP with SHA256 hashes; no deployment or runtime
  validation performed. See `docs/PORT-26.60.md` for exact evidence,
  API changes and remaining risks. 484 tests / 1,330,026 assertions pass, exit 0.
- Tracers move to 0.4.27+. This patch is an upgrade checkpoint, not a new feature.
- Merge dev `5123dba` documentation, preserving the native-arm D1 observations and
  D2 crash/parked-route decision. No native-arm code or new hooks are included.
- Recheck the descriptor workaround: removing the overlay still fails compilation;
  LL's assignment helper still does not prove coverage of native assignment calls.
  Cursor replacement uses declared fields but its equivalence remains unverified.

## [0.4.25] - 2026-11-05

### Changed - sleeve UV half-texel inset experiment (preliminary user acceptance)

- User result (2026-11-05, hi2): the thin skin-coloured line at the right sleeve end is no longer
  visible. **Preliminary acceptance only**: the default arm has no sleeve pixels at the arm root,
  so the behaviour with a real sleeve texture (cuff row shift, compressed spans, edge colour
  differences on custom skins) is unverified. The user did not report each backend separately.
  Re-check with a sleeve-textured skin once classic skin binding works.
- The same session ended in a client crash while the user toggled ray tracing repeatedly. The
  dump (`Minecraft.Windows.exe.72248.dmp`, access violation) faults inside `D3D12Core.dll`, not in
  `tacz.dll`; it is recorded as a driver/renderer-side crash, not attributed to this change.

- Sleeve-layer faces of the first-person arms now sample 0.5 skin texel inside each face edge
  (`sleeveUVInsetTexels` in `src/model/PlayerArms.h`; 0 restores the original UVs exactly).
  Base arms are unchanged. The inset is in actual skin texels, 0.5/64 on a 64x64 skin and
  0.5/128 on a 128x128 one; the texture size is part of the mesh cache key.
- Purpose: the user reported a thin skin-coloured line around the right sleeve end (visible on
  normal, deferred and RTX). Offline checks reproduced bilinear and UNORM16 edge bleed from the
  neighbouring skin pixels; this is a trial, not a confirmed root cause.
- Offline result: 48 sleeve faces, 104,544 float and packed sample points, bilinear weight
  outside the face 0, margin 0.5 to 0.501839 texel; with the constant at 0 all 384 vertices and
  packed words equal the old values. Cost: on a 64 skin the 3/4/12-texel spans keep about
  66.64%/74.98%/91.66% of their mapping, the coloured cuff row shifts, and custom skins may show
  edge-colour differences at box edges. Java does not inset, so this deviates deliberately.
- See `docs/SLEEVE-INSET.md`. Validation: server/client Windows x64 Release passed (server
  staged first); full suite 483 cases / 1,330,013 assertions, zero failures. Not deployed
  until the user can compare line visibility on all three backends.
- Version moved to 0.4.25 because 0.4.24 (skin investigation, below) was already merged;
  tracers follow in 0.4.26+.

## [0.4.24] - 2026-11-05

### Changed - classic skin investigation and publication guard, binding still blocked

- Rechecked the actual 26.51.9 client SDK: ClientSkin/System/Info declarations were already
  used by 0.4.20; GeometryPtr, SkinProcessingRequest, PersonaNetworkHandlerDelegate and
  FrameUpdateContext remain empty. No verified local-player render read contract emerged.
- Read-only hi2 Windows inspection confirms a separate skin-resource entity registry and
  distinct metadata/texture publication stages. Preserve ThreadOwner and all conservative
  eligibility/identity gates; no new hook, RVA call or binding claim. The 9 actual hi2
  diagnostic entries all reject at the local owner gate before registry lookup.
- Reject dirty skin metadata even when valid and an old GPU texture is still loaded;
  synthetic A -> B -> A regression covers that publication interval. Added exact SDK
  signature/ClientSkin size assertions. Sleeve UV/geometry remain outside this task.
- Synchronize xmake/tooth/BP/RP/version tests to 0.4.24; tracers follow in 0.4.25+.
  See `docs/SKIN-0.4.24.md` for graded evidence, missing API/contracts and deferred live checks.
  This is an investigation/protection build, not implementation or acceptance of binding.
- Validation: server/client Windows x64 Release passed (server staged first; final client);
  full suite 483 cases / 1,297,062 assertions, zero failures/skips; focused skin suite
  6 cases / 80 assertions. DLL/PDB, packs, graded research evidence, logs and SHA256 in
  sibling `skin-bind-0.4.24-artifacts`. CRLF; no deployment, game operation, push or dev merge.

## [0.4.23] - 2026-11-04

### Verified - 0.4.23d long trail and sustained fire, user RTX/RPG (2026-11-04)

- With the user's UtilityRenderDistanceExpansion 0.1.6 installed on both sides and the
  campfire soft cap at 6000: no stutter during sustained fire; the smoke extends very far
  with no missing particles during rapid fire (user, RTX, RPG).
- Same-window log: capDropped=0 throughout; peakLive max about 1679 of 6000; per-tick submit
  peak about 1.1 ms; single submit maximum about 0.9 ms.
- Not accepted: exact reach (not measured), multiple simultaneous shooters, normal/deferred
  backends, other campfire guns. The long reach depends on the user's separate mod;
  without it the smoke stops near the native tracking range (~80 blocks), which is also
  roughly where Java stops. Terrain collision is still missing.

### Fixed - Named trail missing birth segment (pending in-game validation)

- Same-version0.4.23d capacity correction, pending range/load retest: user accepted
  c first-shot smoke from3 blocks and no firing hitch. With the user's independent
  UtilityRenderDistanceExpansion0.1.6 (server actor_interest_chunks32, client
  entity_range512), hi2 20:30:52–55 emitted129+71=200 then capDropped139/200/50
  (389 total);20:31:03–05 emitted177+23=200 then capDropped187/200 (387 total).
  Raise owning-client campfire Maximum from200 to6000, including named/replay/native
  fallback leases; retain finite protection, existing expiry/ack and drop-new policy.
  Native occupancy is unread; unlimited accumulation under rapid fire/multiple
  shooters is unsafe. About600 requests/RPG, not a guarantee of6000-particle performance.
- Add window-local estimated peakLive to existing softCap/submit cost summary;
  include carried leases at reset, not native live particles. Production vector
  scan benchmark and boundary/expiry tests cover6000; no speculative index rewrite.
  Probe/trailtest8/64, AWP/smoke/mycelium, actor guard,100ms, physics/driver and sleeves unchanged.
- Long-range trails depend on the user's own expansion mod, not bundled or required
  by this project. Without it, native tracking still stops new smoke around80 blocks.
  Java clientTrackingRange is80 blocks: beyond80 is an extension, not Java parity.
  Version stays0.4.23; no overall acceptance or new live test claimed.
- 0.4.23d production Budget CPU evidence (Windows x64 Release,1000 samples/group):
  at200/6000 leases, advance+10ack mean0.906/19.362us (6000 p95=23us);
  plus20 pending and10 pendingToken scans mean3.525/83.305us (6000 median78.6,
  p95=129.5,max280.7us); alternating-half expiry mean0.175/5.903us. Tail-token
  fixtures conservatively exercise near-full scans; fixture copy/assertions are
  outside timing. These microsecond costs do not justify an index/state rewrite;
  native map/API, locks, GPU/frame load are excluded, not a worst-case bound.
- 0.4.23d validation:482 cases /1,297,053 assertions passed,0 failed/skipped,
  including6000-cap drop-new/no-eviction, dual-clock expiry/reuse, native shared
  capacity, replay capacity and peakLive window/cancel tests. Windows x64 Release
  server30.594s staged before final client33.750s. Complete binaries/packs, matching
  DLL/PDB and hashes in `trail-campfire-0.4.23d-artifacts`; CRLF, independent commit,
  no deployment/game operation/push/dev merge. Range/rapid-fire acceptance pending.

- Same-version0.4.23c diagnostic-cost correction, pending retest: user restart/hi2
  RTX/RPG test of4a6ca94 confirmed warmup1ms/map0ms and cached resources, but the
  first shot replayed only1 request then late-dropped (smoke about6 blocks, firing hitch).
  Supplied breadcrumb sample1 took57ms enter-to-return,49ms before API; about40ms
  came from ~30 synchronous WriteFile+FlushFileBuffers steps. Multiple candidates
  amplify this into a main-thread hitch; this is not acceptance.
- Default detailed breadcrumbs off via model/TrailBreadcrumb.h::Detailed=false.
  Lazy compile-time call-site gating skips argument construction, sampling locks
  and disk I/O across route/submit/initializer/observed. Retain session, once/epoch
  warmup and first-failure records; manually requested bounded trailtest unchanged.
  Set Detailed=true/rebuild only for crash forensics, not performance acceptance.
- Add whole-submit submitCalls/submitTotalUs/submitMaxUs/peakTickSubmitUs to existing
  rate-limited summary (all exits and cleanup, separate from API-only timings).
  Preserve map construction and per-value roundtrip safety; no evidence justifies
  deleting checks. Capture-based100ms remains strict; late/deadline reasons remain.
  See FIRST-SEGMENT-0.4.23.md for estimates, measurement limits and restart retest.
- 0.4.23c validation:480 cases /1,255,324 assertions passed,0 failed/skipped;
  includes disabled argument/writer/file/window checks, enabled forensics writer,
  first-failure bounds and all-exit submit/tick-peak timing tests. Windows x64 Release
  server30.984s staged before final client34.421s; matching DLL/PDB, complete packs
  and hashes in `trail-campfire-0.4.23c-artifacts`. CRLF; no deployment/game operation/
  push/dev merge; version remains0.4.23, pending restart first-shot/hitch retest.

- Same-version cold-first-shot correction (0.4.23b artifacts, pending retest): user
  hi2/RTX/RPG test of d63b9b5 had no first-shot segment (`submit-rejected:1`),
  while shot2 replayed8 requests with no drops and smoke from the owner3-block boundary.
  Supplied breadcrumbs show ~75ms first-submit preparation including resource checks;
  the capture-based100ms deadline rejected it. This is not acceptance.
- Move resource checks and one disposable, identical deserialize/copy/clear/set/readback
  Molang preparation into the existing first owning client tick, before age0 capture.
  No particle API calls or leases; preserve per-submit map construction semantics.
  Reload excludes preparation; scope/epoch validation prevents stale success/failure
  publication, and reload completion re-prepares on the next owning tick. Failures
  keep existing scope fail/native fallback semantics (never enum-replay a first segment).
- Keep capture-based100ms and next-tick/age1 bounds unchanged. Distinguish late,
  submit-rejected-deadline and submit-rejected-other; one warmup.complete breadcrumb
  per epoch includes completion UTC and resource/map/total elapsed time. Warm-path
  allocation/synchronous diagnostic I/O can still exceed the bound: pending restart/
  first-RPG3–8-block retest, not a guarantee. See FIRST-SEGMENT-0.4.23.md.
- Correction validation:478 cases /1,254,894 assertions passed,0 failed/skipped,
  including5 pure preparation-state cases and bounded warmup breadcrumb writer checks.
  Windows x64 Release staged server-first/final-client, DLL/PDB identity, complete
  packs and SHA256 evidence in `trail-campfire-0.4.23b-artifacts`; version stays0.4.23.
  No deployment/game operation/push/dev merge in this correction work.

- Follow the accepted0.4.22c hi2/RTX RPG smoke with a bounded birth-segment fix.
  Metadata/driver age0 previously advanced without a resolvable native actor;
  first particles at age1 missed about8.17 blocks of RPG travel. Existing endTick
  has no intervening native birth processing; listener declarations alone do not
  prove an earlier safe emission boundary. Reuse existing ticks/hooks instead.
- Cache only the first metadata-applied age0 missing-actor named segment; one per
  projectile,64/client, count<=50. Freeze generic candidates and capture-time owner
  exclusion; count0 takes no random draws. Require next client tick/age1 AND <=100ms,
  matching live native actor/scope/driver, then consume once before current age1.
  Removal/correction/expiry/scope loss cancels first; no enum replay or retry.
- Reserve the shared campfire budget (originally200,6000 since0.4.23d) before each replay submission;
  capacity failure drops remaining candidates. Debit one nominal tick of particle
  life, pass nominal age offset for alpha, retain historical positions/velocities
  without fake integration. Log bounded capture/replay/drop-reason summaries.
- Preserve smoke/mycelium (AWP first segment still unfixed), physics/correction/drive,
  actor guards,8/64 probe budgets and sleeves. No new hooks/E/P getters/RVA calls.
- Synchronize xmake/tooth/BP/RP/version tests to0.4.23. Tracers follow in0.4.24+.
  See `docs/FIRST-SEGMENT-0.4.23.md` for rules, Java differences and the one-RPG retest.
  Full synthetic suite:473 cases /1,254,674 assertions passed,0 failed/skipped;
  includes9 first-segment cases exercising the production gate/cache/sampling/
  dispatch/budget model. Windows x64 Release artifacts are staged server-first,
  final client, with matching-version complete packs, DLL/PDB identity and SHA256
  checks in `trail-campfire-0.4.23-artifacts` (sibling of this worktree).
  Changed/new files use CRLF; no deployment/game operation/push/dev merge.

## [0.4.22] - 2026-11-04

### Verified - Named campfire trail, user RTX/RPG acceptance (2026-11-04)

- `/taczparticle trailtest` on hi2: control `tacz:smoke_probe` and `trail_exp_0..4`
  were created by the engine; `trail_exp_5` (adds back `particle_motion_collision`) was
  not; the production definition without collision was created. The collision component
  makes the engine drop the whole definition silently. The exact illegal field was
  not located (content log was off).
- Production RPG fire: 60 named requests, 60 observed appends, no fallback.
- User confirmed (RTX, RPG only): the trail is continuous along the path past the old
  32-block cutoff; it starts fully opaque and fades out gradually like Java; apart
  from one difference (particles near the camera right after firing) it looks like Java.
- Not accepted: normal/deferred backends, other campfire guns, sustained-fire load.
  Terrain collision is missing and the user deferred it to later.

### Investigated - Named campfire no-append, bounded experiment (0.4.22c)

- User deployed b/dev `530d5ed` to hi2 / RTX and confirmed no crash. Logs show70
  named requests, zero observed named appends, then timeout/native fallback. Visible
  short/translucent smoke is fallback; the rejection cause remains unconfirmed.
  Actual content logging was disabled; no prior parser error recovered.
- Check collision types/radius, random acceleration and variable lifetime against
  official references/installed vanilla; no proven illegal field. Production removes
  only collision as an unconfirmed isolation candidate, retaining Java motion,
  gravity, life, size, blend and .95-to-.05 late fade. Terrain collision is temporarily
  absent; do not claim a confirmed generation fix.
- Add `/taczparticle trailtest`: one eight-request run/process on existing probe
  ticks/API/hooks, unchanged8/64 limits. Compare original probe, renamed variables,
  unclamped life, size, random acceleration, Java alpha, original collision, then
  collision-off production identifier. Match effect+probe token independently;
  experiments never count as production acknowledgment and have no native fallback.
- Add active-RP structural preflight labeled nativeRegistry/MolangCompile unverified;
  preserve first12 synchronous production submissions, add first12 distinct effect
  names and48 bounded experiment records including per-effect results. No E/P
  getters, global count sampling, new hooks or RVA calls.
- Document hi2 vanilla `particles_alpha` versus probe blend, correct five-second
  fade endpoints and size/continuity/range limits. See `docs/CAMPFIRE-NAMED-0.4.22c.md`
  for evidence and the one-deployment retest. Version0.4.22 remains unaccepted.
- Validation: server Release built/staged first, final client Release built;
  all464 tests /1,254,204 assertions passed. CRLF; new c artifacts contain DLL/PDB,
  manifests, packs, evidence and SHA256SUMS. No deployment/game operation/push/dev merge.

### Fixed - First-shot RPG crash, dump-confirmed resource preflight assertion (0.4.22b, pending retest)

- RTX / `tacz:rpg7` reproducibly exited on the first shot. Match the deployed DLL/PDB
  and unwind the dump with `.pdata/.xdata`: `checkResources` reused JSON's nonempty
  string for the texture load. Windows `ResourcePack::getResource` asserts
  `resourceStream.empty()` then deliberately writes DEADC0DE to address zero.
  The dump's output length1843 matches the loaded JSON, before Molang or named API.
- Clear every resource output at the actual loader boundary, including partial
  failed reads. Keep particle JSON/collision, residency, sampling, budget and
  native view settings unchanged. No speculative RTX/JSON workaround.
- Add synchronous `mods/tacz/data/campfire-trail-breadcrumb.log` checkpoints for the
  first12 submit attempts, plus bounded route/capture entries; WriteFile and
  FlushFileBuffers per record, not the asynchronous logger. Track native steps,
  map lifetimes and token-correlated initializer observations without new hooks.
  No-pending-request guard avoids querying every vanilla emitter's effect name.
- Version stays0.4.22; this fixes the identified code defect, not visual acceptance.
  See `docs/CAMPFIRE-CRASH-0.4.22b.md` for verified frames and the one-shot retest.
- Validation: server Release built/staged first, final client Release built;
  all460 tests /1,254,049 assertions passed. Added regression coverage for the
  production clear-before-load helper, process breadcrumb limits/token dedup,
  pending observers and immediately readable CRLF file records. New artifacts:
  `trail-campfire-0.4.22b-artifacts` (DLL/PDB, manifests, packs, SHA256SUMS).

### Added - Campfire named production ammo trail (pending in-game validation)

- Default only `campfire_signal_smoke` to `tacz:trail_campfire_signal_smoke`:
  once/instant1, production velocity/lifetime units, Java-like size/alpha/gravity,
  per-frame random horizontal acceleration and non-bouncing terrain collision.
  Keep generic Java sampling and native bullet residency; no named 32-block camera
  mirror. Smoke, mycelium, unknown kinds, isGlobal and native view settings stay unchanged.
- Share a conservative 200-request local lifetime estimate across this client's
  campfire trails, including native rollback appends. Drop new candidates at cap;
  never shorten life. Reject life<=0 or >1200 ticks. No native E/P reads, new hooks,
  RVA or handles. Log bounded request/cap/API-time summaries, not GPU/frame claims.
- Add an explicit constant rollback and one-shot scope failure latch. Check active
  RP resources before dispatch and observe unique-token appends at the existing
  initializer boundary. Missing/failed initialization switches future candidates to
  native without replaying possibly queued named requests.
- Synchronize xmake/tooth/BP/RP and version tests to 0.4.22. See
  `docs/CAMPFIRE-TRAIL-0.4.22.md` for parameters, official per-frame Molang evidence,
  Java collision differences, rollback and the short RPG test. Sleeve seam work
  and tracers follow in 0.4.23+; AWP first-segment behavior remains unchanged.
- Validation: Windows x64 server/client Release builds passed; server staged before
  final client configuration. All 457 tests / 1,253,749 assertions passed, zero
  failed or skipped. Independent artifacts:
  `C:/Users/MRUIAW/AppData/Local/Temp/opencode/trail-campfire-0.4.22-artifacts/{server,client}/`
  (each contains tacz DLL/PDB/manifest and packs). No deployment or game operation.

## [0.4.21] - 2026-11-04

### Fixed - Crouching hip-fire cant trigger (pending in-game validation)

- Pass the visible gun's parsed `can_slide` into its animation context on every
  refresh and implement Java `shouldSlide()` as crouching AND can_slide. Both data
  and context default to true. Previously the Lua API always returned false.
- Reuse the existing pack/default `slide`, `slide_idle`, `slide_back` state machine
  and animation assets. ADS intent and active main actions retain the existing Lua
  gates; standing, reload and put-away restore the authored pose. Session replacement
  starts a fresh context/controller. No fixed cant angle, per-gun special case,
  new hook or spread change. Custom scripts retain control of their own states.
- Add integration coverage of standing/crouching, disabled gun data, actual root
  rotation, ADS before full aim, reload recovery and put-away/new-gun isolation for
  the built-in and real AK47 state machines. Existing spread precedence tests remain.
- Synchronize xmake/tooth and BP/RP versions to 0.4.21. Classic skin 0.4.20 remains
  unaccepted; this independent animation fix does not resolve its ownership blocker.
  Tracers now follow in 0.4.22+. See `docs/CROUCH-SLIDE-0.4.21.md` for evidence,
  validation and the short in-game checklist. Deployment and user validation pending.
- Validation: Windows x64 server/client Release builds passed; server staged before
  the final client build. All 445 tests / 1,245,835 assertions passed, zero failed or
  skipped; generated variant manifests and staged BP/RP agree on 0.4.21.

## [0.4.20] - 2026-11-03

### Investigated - Windows particle sampling synchronization blocked (2026-11-04)

- Trace the authorized hi2 Windows image's matched engine E/P getters, tick,
  create/clear writers, three caller levels and the existing effects render boundary.
  Record addresses and image hash in `docs/PARTICLE-WINDOWS-SAMPLING-0.4.20.md`.
  The scheduling/join contract excluding all same-engine writers remains unproven;
  no native count reads, reclamation state machine or new hook were added.
- Getters also update HashedString match caches; const lookup alone is insufficient
  for concurrent sampling. Engine lastTickTime advances before the paused branch,
  so timestamp changes alone cannot establish two normal simulation updates.
- Documentation only, independent clean/ff-only baseline dev@721a818. Keep 0.4.20
  and 8/window, 64/process; no new requests, project build/test rerun, game operation,
  deployment, push or merge into dev. No reclamation command is available yet.

### Investigated - production particle integration design (2026-11-04)

- Add `docs/PARTICLE-INTEGRATION-PLAN.md` with local TACZ/1.20.1 bytecode
  evidence: direct createParticle has no camera/settings gate; these kinds have
  no ParticleGroup, use shared 16,384 queues per render type with oldest eviction,
  retain distinct lifetime/tick behavior, and clear on world changes.
- Trace once expiry, empty-particle hasExpired, engine erase/deleting destructor
  and delayed count refresh in the owned Education copy. Actual SDK effect counts
  and the existing render context offer a no-new-hook observation candidate;
  target Windows tick/render serialization and dynamic drain remain unverified.
  Leases are not native reclamation evidence; incomplete manual-handle ABI remains blocked.
- Recommend campfire-only named migration after validation, preserving smoke and
  mycelium routes and 200/50 bounds, with conservative batches waiting for complete
  native drain before reuse rather than presumed per-token reclamation.
  Removing the named route's old particle radius
  while retaining native bullet residency is an explicit review item, with no
  artificial 256-block ceiling. AWP remains unfixed; document birth-boundary checks
  and a bounded, separately reviewed age-0 snapshot alternative.
- Quantify RPG nominal demand at 1,000 live particles/emitters versus the tested
  eight and retained cap200. Propose gated 16/32/64/128/200-request windows,
  native drain and CPU/API/frame/GPU observations with circuit breakers; no budget
  increase is authorized or implemented. Existing probe remains 8/window, 64/process.
- Documentation only in the independent worktree, clean ff-only dev@6836cee.
  Version remains 0.4.20; no code/RP changes, build, deployment, game operation,
  push, merge into dev or rerun of accepted isolated tests.

### Sampled - isolated acceleration/range/stream capabilities passed (2026-11-04 12:00–12:02)

- User confirms normal falling, all four far particles visible, and no stutter
  during continuous emission. Main agent reviewed hi2 latest.log on dev@0ba016c;
  backend remains unspecified. Sample windows1/2, tokens1/2 each append1/1 with
  acceleration(0,-.2,0), lifeNs3e9 and consistent parameters: this motion sample passes.
- Range windows3/4 each append4/4, apiErrors0, sizeScale8, offsets64/96/160/256.
  Camera distanceSqr values are 4097/9246.751/25810.97/65793.8 and
  4097/9342.444/26052.479/66163.53. All wouldLevelReject=true at radius32;
  furthest actual camera distance is about257.2 blocks. Visibility accepts only
  this scale8 sample, not scale1 discernibility at256 blocks or unlimited range.
- Stream windows5/6 each have 8 calls/entries/completed/appends, missing/errors0.
  API total/mean/max are 44.8/5.6/7.8 and 42.6/5.325/7.2 microseconds;
  initializer delay mean/max are 604.2875/816.8 and 550.6/604.9 microseconds,
  within the same client tick. User-observed smoothness passes these eight-particle
  rounds only; no production RPG, multiplayer, GPU/frame-time or native cleanup
  acceptance follows. Raw initializer0 and requested world positions stay separate;
  no new position error is inferred. No repeat of this round is requested.
- Record remaining production design: actual emission volume/lifecycle/reclamation
  and budgets (8 leases/64 process requests are probe limits), generic particle-kind
  mapping preserving AWP mycelium rather than replacing it with smoke, explicit user
  choice of distance policy, and separate review of delayed first-segment semantics.
  Production remains disconnected; AWP missing first segment remains unfixed.
- Documentation only: topic, CHANGELOG and ROADMAP. Version 0.4.20; clean tree
  ff-only dev@0ba016c was already up to date. No code/RP changes, build or test rerun.

### Added - bounded range/stream probe (2026-11-04, acceptance pending at implementation)

- Extend only the isolated probe with `/taczparticle range <dx> <dy> <dz>`:
  normalized finite direction, fixed 64/96/160/256-block offsets, one request per
  20 client ticks. Explicit sizeScale=8 aids observation; all other modes retain
  scale1 and old distance4/31/33/48 remains compatible. Deploy both client DLL
  and updated `smoke_probe.particle.json`; visibility beyond about49 blocks was
  untested at implementation. Subsequent scale8 range acceptance is recorded above.
- `/taczparticle stream` sends eight nearby scale1 particles, one per client
  tick, velocity1/life2/fade1/spread0. Retain 8 leases, dual-clock retirement,
  64 process requests, lifecycle cancellation and the mirrored non-global gate.
  No production mapping, actor guard, AWP timing, caps or isGlobal changes.
- Log named API duration/count, initializer entry delay/completion/appends and
  window totals including in-flight calls. API wall time excludes map preparation
  and includes synchronous diagnostics; it is not frame/GPU time. Reuse existing
  second-level anim-frame logs. Eight particles cannot establish RPG/production
  performance; native cleanup remains unaccepted. Acceleration motion was pending
  at implementation and is accepted for the later sample recorded above.
- Document separate acceleration, old-distance, range and stream rounds with
  fixed cameras and lease waits. Windows x64 Release passed server (8.672s),
  staged server, then client (28.297s; final diagnostic correction rebuild 13.25s);
  final configuration client. All 444 cases /
  1,245,031 assertions passed, zero failed/skipped. Keep 0.4.20; no deployment,
  game automation, push or merge into dev.

### Sampled - nearby and finite-range custom particle (2026-11-04, partial acceptance)

- User reports the smoke looks like Java and movement/disappearance look correct.
  Main-agent hi2 latest.log excerpt, 11:26–11:27, tokens 1–11: single-particle
  samples, velocity (1,0,0), acceleration zero, life 2s/fade 1s/spread zero;
  all appended, actual vx=1/vy=.0015...0383/vz=0, lifetime 2e9ns,
  emitter params (0,0,0,2,1), map/sentinel checks true, radius32/distanceSqr20.
  Backend was unspecified; this accepts only this nearby appearance/motion/
  disappearance sample. Acceleration was pending at this sampling stage; later
  acceptance is recorded above. Three backends and emitter cleanup remain
  pending; the later finite-distance sample is recorded below. AWP timing and
  production particle policies remain unchanged.
- User subsequently confirms all four distance samples are visible. Main-agent
  11:31–11:32 logs show multiple four-request windows with 4/4 appends. Tokens
  26–29 have distanceSqr 17/968.0095/1123.7367/2377.2969; the last two are marked
  wouldLevelReject=true at radius32 (about 33.52/48.76 blocks). Tokens 22–25 also
  all append, at distanceSqr 17/966.4275/1169.8726/2436.1794 (up to about49.36
  blocks). This sample's named API can append and display beyond the production
  32-block gate within the tested range; unlimited distance, other backends and
  production AWP repair are not established. This visibility feedback alone did
  not accept acceleration motion; that was confirmed in the later sample above.
- Correct probe-only position diagnostics: native automatic tick passes zero
  origin offset, initializer writes shape+offset and conditionally applies attachment
  transforms. Raw CommonParticle position is not established world position.
  Replace the misleading cross-space `positionError` with raw initializer position
  and separately labelled requested world position, leaving world position unobserved.
  SDK declarations and saved Windows disassembly references are recorded in
  `docs/PARTICLE-PROBE-0.4.20.md`; no guessed emitter translation is applied.
- `maximum=1000` is the instant emitter's native default capacity, not a change
  to production caps or the probe's request budget. Follow-up does not deploy or
  interrupt the user's acceleration/distance tests; version remains 0.4.20.
- Validation: client Windows x64 Release passed (15.078s), final configuration
  remains client. No server/logic changes; the prior 441-case suite was not rerun.

### Added - isolated custom particle probe (2026-11-04, live acceptance pending)

- Default-off `/taczparticle start|sample|distance|stop|status` queues bounded
  owning-client-tick requests through the typed named particle API. The generic
  `tacz:smoke_probe` RP definition uses one instant particle per once emitter,
  vanilla smoke texture, blend material, parameterized motion/lifetime/fade and
  explicit approximations to Java smoke. No production ammo mapping is changed.
- Create owned Molang maps through the native deserializer; verify float parameter
  roundtrips and source/copy/clear isolation. Extend the existing initializer hook
  with read-only token observations; distinguish requests, appends and visibility.
- Cap each window at 8 requests and 10 seconds/200 ticks, retain conservative
  dual-clock leases across cancellation, and cap each process at 64 requests.
  Lifecycle changes cancel pending work; native emitter cleanup remains unmeasured.
- Only explicit `distance` mode omits the mirrored non-global distance gate for
  the 4/31/33/48-block comparison. Production `isGlobal=false`, caps, actor guards
  and AWP timing remain unchanged. Initial live sampling was pending at this commit;
  subsequent limited nearby and finite-distance acceptance is recorded above.
  Later scale8 visibility up to about257.2 blocks is recorded above; original-size
  visibility beyond about49 blocks and natural cleanup remain unknown; see
  `docs/PARTICLE-PROBE-0.4.20.md`.
- Validation: sequential server/client Windows x64 Release builds passed; final
  configuration is client. All 441 cases / 1,244,949 assertions passed with zero
  failed/skipped. Version remains 0.4.20; no deployment or merge into dev.

### Changed - bounded generic ammo arrival and rejection diagnostics

- Reuse `/taczammo diag 0..16` to correlate driver/visual inbox arrival, metadata
  application, first observed actor and first eligible particle tick by shot identity.
  Record missing metadata/actor and duplicate-age counts in one bounded summary.
- Include selected particle configuration, all candidate/owner exclusions, existing
  rejection stages, observed initializer-full subset and actual append counts.
  Limit each arm to 20 seconds/400 ticks, 16 shots and 64 particle lines per shot.
- User RPG sampling confirmed radius-32 rejection at about 20 live particles with
  maximum 200. AWP first-opportunity/radius hypotheses initially awaited live sampling;
  the subsequent two-shot result is recorded below.
  Keep particle behavior, native caps, range flag and hooks unchanged. Synthetic
  fixtures and exact sampling commands are in `docs/AMMO-0.4.19.md`.
- Validation: server/client Windows x64 Release builds and test build passed;
  436 cases / 1,244,799 assertions passed, zero failed/skipped. Client Release
  remains configured. These checks preceded the AWP live test; no particle-behavior
  fix is claimed.

### Diagnosed - AWP missing particles (2026-11-04, fix pending)

- User hi2 sampling, main-session `latest.log` review: serials 39/40 at 01:28:56
  and 01:29:06 received driver/visual metadata at age 0. Metadata applied at age 0,
  but the actor was missing; first actor/eligible tick was age 1 at speeds
  57.6291/58.4066 blocks per tick. All 25 candidates at every recorded age 1–4
  were rejected by radius 32, with zero appends; first minimum camera distance was
  about 59.5 blocks. The missed age-0 actor opportunity followed by distance
  rejection is established for these two shots.
- No capacity refusal was observed: other rejection counters were zero.
  `sample=false maximum=0` means no initializer sample, not cap zero. These two
  zero-append shots do not verify occasional short trails or readiness frequency.
- Documented Java/current-driver comparison and repair candidates: bounded delayed
  first-segment replay, deferred visual start, and custom-emitter distance handling,
  each with semantic tradeoffs and evidence still required. Proposals only;
  actor guards, timing, `isGlobal=false` and caps remain unchanged. See
  `docs/AMMO-0.4.19.md`. Documentation-only validation; no rebuild or deployment.

### Investigated - owner/publication hook (2026-11-04; blocked)

- Reviewed the authorized hook route against the actual client SDK and the
  supplied 00:14 diagnostics: unset/different local owner threads still reject;
  global update/render correlation cannot establish this skin's ownership.
- Resolved the earlier IDB access blocker using an authorized dedicated copy;
  the existing session remained untouched. Native update/setter instructions
  establish that shared serialized owners remain mutable. Geometry completion,
  resource initialization and later texture creation/replacement are distinct.
- Traced incoming request sequence allocation, UUID-map supersession and checks
  before apply/geometry completion. This path has stale-request rejection;
  it does not yet prove current Windows owner access or GPU/resource publication.
- Binding remains blocked on coherent metadata-copy exclusion and Windows
  player/world/resource/render ordering. No speculative hook or guard removal;
  concrete addresses, remaining obligations and validation limits are recorded
  in `docs/SKIN-0.4.20.md`; ROADMAP is unchanged.

### Changed - live skin failure diagnostics (binding remains blocked)

- hi2 testing of `da44262` never bound a skin: the serialized owner gate rejects
  before registry lookup. Keep the guard; native ownership and render publication
  remain unproven. No texture-binding fix is claimed.
- Existing `/taczskin diag` now separates missing/uninitialized/different-thread
  owners and correlates render/last global update threads with bounded logging.
  Observer records only TACZ-owned thread/count data; no new hook or guarded
  metadata read. See `docs/SKIN-0.4.20.md` for evidence and log instructions.

### Added - classic first-person player skins (pending live acceptance)

- Option A selects the current native skin color texture from the existing typed
  Minecraft `ClientSkin` registry. Current local-player shared ownership and exact
  full ID must agree with one unique referenced entry; uncertain associations use defaults.
- Require completed geometry, valid/loaded/non-missing color data, usable typed
  resource owners, a square 64/128 atlas, and agreeing authoritative arm-size/classic
  geometry metadata. Keep the existing wide/slim arm and sleeve cubes and gun matrices.
- Revalidate every arm draw; retain native data/handle only through that draw.
  Removed the one-second skin probe and event-time weak texture selection. Pending,
  unsupported or changed identities immediately select Steve/Alex; no old native cache.
- Existing update observer supplies invalidation only; no new hooks or CPU skin copies.
  `/taczskin diag 1..64` reports decision changes for at most 30 seconds; `0` stops.
  World exit, dimension and render-resource changes clear skin diagnostic/thread state.
- Synthetic association/readiness/layout/transition tests added. Runtime acceptance,
  including engine render-phase ownership, remains pending; see `docs/SKIN-0.4.20.md`.
- By user decision the original 0.4.20 tracer slot is assigned to classic skins;
  tracers now follow in 0.4.21+.

## [0.4.19] - 2026-11-03

### Added - ammo entity models and flight particles

- Added generic ammo entity model and texture resolution for any ammo display that
  declares both `entity.model` and `entity.texture`, independent of tracer state.
  Models use the resident native bullet actor, Java-derived interpolated pose, and
  the existing typed world-effects render pass.
- Added the versioned JSON v1 visual companion alongside the unchanged 91-byte
  bullet-drive payload. It carries ammo, gun/display, owner and motion metadata to
  every same-dimension client that may track the bullet; removal and lifecycle
  clearing are explicit.
- Added Java flight-particle branches, owner exclusion, lifetime initialization and
  the accepted mappings `smoke` -> `minecraft:basic_smoke_particle`, `mycelium` ->
  `minecraft:mycelium_dust_particle`, and `campfire_signal_smoke` ->
  `minecraft:campfire_tall_smoke_particle`.
- Native vanilla emitter caps are retained: 50 for basic smoke, 50 for mycelium
  dust and 200 for tall campfire smoke. A rejected request spawns nothing. This is
  an accepted divergence from Java's full per-layer count and oldest-first eviction;
  restoring Java's full count is future roadmap work.
- Stage 5 ordering is now ammo entity models/particles first; tracers move to 0.4.20+.
- Synthetic coverage includes companion versioning, Java pose/math, particle branches,
  mappings, reservations and generic model selection. Subsequent user acceptance
  and the unresolved smoke investigation are recorded below.

### Changed - RPG smoke rejection diagnostics

- User reported model orientation, all three render backends, removal, rejoin and
  gameplay checks passed on hi2/BDS; RPG smoke stops after roughly 20 blocks.
- Split bounded opt-in particle diagnostics into reservation, camera-distance,
  upstream native and initializer rejection stages; include scalar emitter counts,
  native maximum, assigned lifetime and append position checks where observable.
- Confirmed Windows velocity uses seconds, the correct tall-smoke mapping and the
  shared 200-particle cap. The 29-append shot log does not establish the rejection
  stage. Particle range and caps remain unchanged; smoke fix/live acceptance pending.
- Sequential server/client x64 Release builds passed; 429 synthetic cases and
  1,244,452 assertions passed. Client Release remains active; version stays 0.4.19.

## [0.4.18] - 2026-11-02

- Tools: e2e helpers moved to BeDD v0.3.1.
- Fixed held gun/arms forcing full brightness: use native player-local lighting
  and resample arms after muzzle effects; deferred/RTX accepted by the user after
  `b9e6894`. Normal follow-up uses vanilla held entity alpha-test/blend materials
  so its fallback shader consumes actor light instead of selecting `Lit=Off`;
  normal live validation pending. Deferred/RTX material paths remain unchanged.
- Recorded later bounded hole lights, 50 ms muzzle lights and blocked per-effect
  PBR self-emission in the roadmap; research and evidence in `docs/LIGHT-0.4.18.md`.

### Added — world-space bullet holes (pending live acceptance)

- One hole per eligible server pellet block hit, sent independently of shooter
  distance/projectile trackers to same-dimension players within vanilla's strict
  32-block impact range. Captures ammo/gun/display identities; excludes explosive,
  cancelled, target and entity hits.
- Java width/lift, random 1/16 texture patch, tracer-to-black cooling, two light
  channels, alpha 0.9 and configurable lifetime/fade in `config/render.json`.
  Uses vanilla's block-destruction particle sprite, not the hit-face texture.
- Fresh typed world effects hook and moving-block SingleBlock blend route for
  normal/deferred/RTX; exception-safe flags, native tangents and no-PBR index.
  The preceding live probe verified smooth translucency in all three backends;
  production holes and atlas sampling still require live acceptance.
- Temporary memory-only `/taczhole uv plain|packed` compares UV encodings on
  existing holes; default **packed** inverts the inspected SingleBlock decode
  within native coordinate quantization. Remove the toggle after the user's
  live choice. Bounded opt-in `/taczhole diag <n>` logs server/client evidence.
- Oldest-first 16,384-hole cap, per-hole collision validation, and world/dimension/
  resource clearing. Approved minor differences: wide lifetime arithmetic and
  finite alpha at fade threshold 1. Synthetic protocol/math/lifecycle/UV tests.
- Documented in `docs/HOLE-0.4.18.md`. Current muzzle flash implementation unchanged;
  trying this route for RTX muzzle flash remains a later roadmap item.

## [0.4.17] - 2026-11-01

### Fixed — use cutout muzzle flash under RTX (2026-11-02)

- RTX now always draws both flash layers with moving-block `RenderlayerAlphatest`
  and the Java-0.1 cutout-mask texture, exactly as the live-tested cutout option.
  **Known limitation accepted for now: hard edges, no additive glow.** Normal/deferred
  retain the existing entity materials/constants; timing, capture and lifecycle unchanged.
- Removed `/taczmuzzle rtx` and its blend/entity branches, selection state, experimental
  diagnostics/tests. `diag` and `layer` remain. Missing RTX cutout material logs an
  explicit error and draws nothing, never silently falls back; one material-use line/world.
- Vanilla translucent held items use `RenderItemInHandDescription` variant 6 (Windows
  1.26.51: `0x1447b4a90 → 0x145e9db80 → 0x1447b5814`); our typed mesh draw uses
  fallback variant 2, where both entity and moving-block blend flash tests blacken
  transparent texels. Real RTX translucency via variant 6 is deferred; see
  `docs/MUZZLE-0.4.17.md` and its link to `muzzle-material-findings.md`.
- No version bump, new hook, push, deployment or game launch.
- Validation: server/client x64 Release and test builds passed; **407 cases / 939,456
  assertions**, zero failures/skips. Removed four experiment cases and added one
  fixed-route regression case. Client Release remains active; final-build live retest pending.

### Historical experiment — RTX muzzle material options (removed, 2026-11-02)

- User live result on `c1b1c48`: both isolated entity flash layers show black transparent
  texels under RTX; normal/deferred are correct. Gun/shell block-material alpha works.
  The exact native alpha/compositing cause remains unproven.
- Client-local `/taczmuzzle rtx <blend|cutout|entity>`, RTX (`lighting==1`) only:
  **default `blend`** uses moving-block `RenderlayerBlend` with original RGBA on both
  layers; **loses additive glow**, energy becomes ordinary alpha blending. `cutout`
  uses `RenderlayerAlphatest` with the shell-style Java-0.1 mask (**hard edges**).
  `entity` restores the existing per-layer entity comparison path.
- Block modes follow the gun's full-bright shader setup/unshifted UVs; normal/deferred
  keep the exact entity materials/constants. Timing, capture, rotation, two-layer sizes,
  lifecycle and gameplay unchanged. `/taczmuzzle layer` works with all options.
- Memory only, reset to `blend` on world exit/mod disable; feedback and one log per
  change. Once-per-world/option/layer submission logs identify actual material/texture.
  Missing selected native material draws nothing with an explicit error, never a silent
  fallback. Final choice pending the user's eye test; **not an accepted RTX fix**.
- No version bump, new hook, push, deployment or game launch.
- Validation: server/client x64 Release and test builds passed; **410 cases / 939,559
  assertions**, zero failures/skips, including four new RTX-selection/diagnostic cases.
  These historical results belong to `dd901c2`; the selector was subsequently removed
  after blend/entity failed live and the user chose cutout for now.

### Added — muzzle layer debug toggle (2026-11-02)

- Client-only `/taczmuzzle layer <both|background|energy>` isolates muzzle draws for
  the open RTX black-transparent-texel issue. Normal/deferred appearance on the material
  group fix is user-accepted; the RTX offending layer/root cause remains unconfirmed.
- Default `both` preserves current rendering. In-memory/client-local only; reset on
  world exit or mod disable, with command feedback and one log line per actual change.
  Only deselected draw calls are skipped; materials, constants, timing, capture,
  lifecycle and gameplay are unchanged. Not an RTX fix or visual fallback.
- Synthetic parse/default/draw-selection/reset coverage; live per-layer check pending.
  No version bump, new hook, push, deployment or game launch.
- Validation: server/client x64 Release builds and test build passed; **406 cases /
  939,443 assertions** passed, zero failures/skips. Client Release remains active.

### Fixed — muzzle material group (2026-11-02, awaiting live retest)

- Resolve `entity_alphablend` / `charged_creeper` through `RenderMaterialGroup::switchable()`,
  not `common()`. Education-copy IDA and Windows 1.26.51 loader/material definitions
  confirm entity materials live in the switchable group; the old group yielded empty
  native material placeholders. Keep separate once-per-world background/energy/light
  diagnostics and explicit per-backend errors, with no cutout/opaque fallback.
- Explicit per-draw UV constants: background `(0,0,1,1)`, glow `(1,1,1,1)`
  (offsetU/V, scaleU/V), matching TACZ's fixed Java `energySwirl(texture,1,1)` request.
  No time scrolling. Both layers retain sky/block `(15,15)` and full-bright setup.
- **User-approved differences:** native background culls back faces and does not
  discard alpha < 0.1 (so near-transparent edges still write depth). Native glow
  uses charged-creeper alpha testing/shader behavior, not a claimed exact Java cutoff
  or shader match. Details: `docs/MUZZLE-0.4.17.md`. Normal should resolve; deferred/RTX
  try the same materials. All three await live validation; **0.4.17 is not yet accepted**.
- No version bump, new hook, push, deployment or game launch.
- Validation: server/client x64 Release and tests built; **403 cases / 939,406
  assertions** passed (two new group/UV cases); client Release configuration active.

### Live failure — earlier diagnostic-only follow-up

- User live test: no flash on AK47, M870 or HK416D. PNG uploads succeeded; both
  attempted materials lacked a native `mPtr` at the descriptor log. Light texture
  status cannot be determined from the old combined error. **0.4.17 is not accepted.**
- Split background/energy/light resolution diagnostics, once per world, including
  attempted group/names and distinct missing-info/missing-native results. Backend
  errors also list all three results. No material replacement or rendering claim.
- Windows strings/native callers confirm candidate names exist, not Java parity.
  Required Education-copy IDA MCP access failed (connection reset / GUI registration
  timeout); investigation was blocked at that time. Existing explicit failures remained on
  normal/deferred/RTX; no new hook, opaque/cutout fallback or version bump.
- Diagnostic follow-up validation: server/client x64 Release builds passed; **401
  cases / 939,393 assertions** passed (three new diagnostic cases); client active.

### Added — local first-person muzzle flash

- Parse gun display `muzzle_flash.texture` / `scale`; load the actual pack PNG, with
  no substituted texture or locator. Trigger one last-shot mark per presented local
  round, including burst/AUTO; none on dry fire, reload, bolt or server pellet spawns.
- Java ramp, random per-shot Z rotation, translucent background and half-size energy
  layer, both full-bright without a world light. Capture the first rendered muzzle pose
  and hold it fixed; render at exactly 50 ms, expire only at age > 50 ms (51 ms test).
- Reuse the existing first-person hook/GPU cache and shell lifecycle scopes. Native
  `entity_alphablend` / `charged_creeper` materials have no cutout/single-layer fallback;
  normal/deferred/RTX shader equivalence remains open until live acceptance.
- Read-only per-frame `client::render::muzzleOffset()` foundation: current posed muzzle,
  x/y unchanged, z multiplied by tan(itemFov/2)/tan(worldFov/2); not used for gameplay.
- `/taczmuzzle diag 0..64` bounded request/capture diagnostics. Silencer suppression is
  explicitly deferred to Stage 7 behind `suppressedByAttachment()`; third-person and
  remote effects remain Stages 7/8. Details/checklist: `docs/MUZZLE-0.4.17.md`.
- Awaiting live acceptance; no new native hook, IDA, push, deployment or game launch.
- Validation: server/client x64 Release builds passed; **398 test cases / 939,368
  assertions** passed, including eight synthetic muzzle cases. Client configuration active.

## [0.4.16] - 2026-11-01

### Accepted — user-tested, 2026-11-01

- Shells are visible and fast on normal, deferred and RTX. Kar98 bolt and shotgun
  pump each eject one shell (not one per pellet). ADS/fast turns, gun switch/rejoin
  are correct; no shot, hit or sound regression.
- Switching to RTX crashed once. The supplied stack contains only `D3D12Core.dll`
  and game frames, no `tacz.dll` frame; judged a game RTX bug, not a TACZ defect.
  Evidence: `logs/crash/trace_2026-11-01_17-47-07.log`.

### Added — local first-person shell ejection

- Real ammo shell models/textures in the existing first-person gun renderer, triggered
  only by Lua `popShellFrom(index)`, including delayed bolt/pump/reload requests. No
  shot/pellet fallback, new native hook, world shell actor, collision or bounce.
- Parse gun display `shell.initial_velocity`, `random_velocity`, `acceleration`,
  `angular_velocity`, `living_time` and ammo display `shell.model` / `shell.texture`.
  Use contiguous posed `shell` / `shell_N` locators, Java analytic motion/spin and
  wall-clock expiry, with 129 shells per window (Java's pre-append `size > 128` check).
- First-visible locator-pose capture stays in the view frame with current gun FOV
  correction. Reuse gun GPU resources/cutout path for normal, deferred and RTX; each
  backend passed user live acceptance. Missing pieces log once without substitutes.
- Session/dimension/selection/resource invalidation; explicit switch clear is stronger
  than Java's cached-model queue behavior, as requested. Local client-only
  `/taczshell diag 0..64` logs bounded request/capture evidence for 20 seconds.
- Synthetic fixtures and `docs/SHELL-0.4.16.md` document math, backend limitations and
  the live checklist. Third-person/remote shells remain Stages 7/8; optional
  world-physics shells are deferred. No shot, hit, sound or bullet protocol changes.
- Live accepted by the user; implementation agent did not push, deploy or launch.
- Validation: server/client x64 Release builds passed; **390 test cases / 939,170
  assertions** passed, including nine synthetic shell cases. Client configuration active.

## [0.4.15] - 2026-10-31

### Accepted 0.4.15 — user-tested, 2026-11-01

- Every5 + client drive stays always on. F3+B is smooth at 0.05x:
  overwrites=0, unexplained=0, corrections about 0.000003 blocks at ages 5/10.
  Rejoining keeps drive on, bullets no longer stall at the muzzle, and hits are unchanged.
- Water was verified in the experiment round (snap 0.000004); the final build was not
  re-tested in water because the pool was gone after a world edit.
- Known differences: clients without the mod see every5 jumps. Native Bedrock actor
  replication uses a fixed 57-offset chunk circle, `dcx²+dcz² <= 17` (radius about
  4.12 chunks), independent of height/settings. Ordinary native client actor collection
  requires AABB overlap with a camera-centred cube of half-width `min(72, fog end)`.
  Bullets beyond these native ranges vanish on the client; Java tracks bullets to
  80 blocks horizontally. Extending visibility is deferred to a **separate mod** by
  user decision. Key symbols and evidence are summarised in `docs/BULLET-0.4.15.md`.
- Temporary rangetest command added/reverted in `8036408` / `45c8699`.
  `IsGlobal` / `IsAutonomous` did not extend the tested range; autonomous retention
  of already-enrolled actors is not a complete long-range replication solution.

### Production default — every5 + always-on client drive

- Server placement is now fixed at spawn, ages 5/10/15/… and the final endpoint;
  authoritative simulation, collision and damage still run every tick. All clients use
  every5, without capability negotiation or per-client tick fallback. Unmodded or
  unavailable-drive clients can wait at the muzzle about 250 ms, then see jumps.
- Removed `/tacz bullet sync`, `/taczbullet mode`, off/tick/drive-filter alternatives,
  packet filtering and motion/hint receive hooks. Passive Absolute/Delta observers remain
  because native position packets are the tested snap source; placement packets remain
  age metadata only. Shared POST-tick and early world-leave integration are unchanged.
- World exit clears bullet records/inboxes, not module drive capability or marker settings;
  added a synthetic rejoin regression. Startup hook failures log once; component checks
  remain menu-safe and deferred until an actor exists, with native every5 fallback if absent.
- Marker defaults **off**, including the BP's initial hidden variant. Use
  `/taczbullet marker 1` to show the yellow cube, `0` to hide it. Diagnostics, status,
  `bdebug` speed/moveTo/teleport controls, 80-block spawn cutoff, water physics and tested
  before-/after-step snaps are retained. Tracers and ammo models remain future work.
- User's 11:31–11:33 retest: every5+drive dry overwrites/unexplained 0/0, max snap .000002;
  temporary-pool water max snap .000004. F3+B smoothness was visually accepted.
  Tick+drive-filter still had one unexplained overwrite and is not retained. The final
  production-default build/rejoin fix was subsequently accepted on 2026-11-01 above;
  version stays 0.4.15. See `docs/BULLET-0.4.15.md` for evidence and validation limits.

### Historical live fix — native interpolator ownership and correction ages

- The 10:35 live run confirmed Delta-only movement and near-zero per-tick dry-air
  physics error, but native interpolation pulled driven actors back without new packets.
  Drive modes now replace the existing interpolator's position/rotation/head-yaw targets
  and zero all three step counts after the client step/correction; absent components
  are reported once per armed bullet, never fabricated.
- Placement-age metadata now identifies the age of each native position, rather than
  guessing from its arrival tick. Every5 placement and drive-filter share the same
  position-age predicate; corrections apply before/after the owning step in the same
  client tick, then the native override wins. Diagnostics expose the source age,
  correction phase and interpolator before/used state. Matching server/client builds
  are required. At that stage, water/retest were pending; later results are recorded above.

### Historical experiment — superseded by the production default above

- Runtime-selectable native bullet placement (`tick` / `every5`) and client control
  (`off` / `drive` / `drive-filter`), retaining server-only collision and damage.
  Supported absolute/delta/motion/hint receive hooks measure/filter native updates;
  position corrections snap like Java's inherited `Entity.lerpTo()`.
- Spawn/removal protocol scoped to same-dimension viewers within 80 blocks at spawn,
  shared air/water stepping (water friction 0.4, gravity ×0.6), native current/previous
  position writes, and a switchable tiny yellow marker. No projectile count cap.
- Bounded opt-in paired diagnostics expose native overwrites, packet kinds/filtering,
  correction sizes and placement schedules. World/dimension/leave cleanup and pure
  synthetic tests added. Native interpolation/tracking remain live-test questions;
  see `docs/BULLET-0.4.15.md` for commands, limitations and the complete test matrix.
- Not production tracers, ammo entity models, bullet holes, prediction or a final
  architecture selection. Water changes authoritative trajectories; dry-air drag
  now also preserves Java's float subtraction before promotion to double.

## [0.4.14] - 2026-10-31

### Accepted 0.4.14 — user-tested, 2026-10-31

- Strafing/turning hit whenever the crosshair was on target. AK47 hip fire used
  STAND 4.5 at rest and MOVE 5.0 while walking/jumping; inherited velocity was zero.
- `/tp`, ender pearl and chorus fruit all produced teleport mark/ack, with bullet
  origin at the new position. The user accepted 0.4.14; known differences remain.

### 0.4.13 diagnostics — live-tested, not gameplay acceptance

- User's paired 01:59 strafe-and-turn logs: the client picked the stationary zombie
  about four blocks away on 16/16 shots; the server hit 7/16. Matched client/server
  yaw: #379 61.35/65.54, #383 38.15/50.29, #393 0.71/3.21. Server origin lagged
  the client eye by about 0.3 blocks; missed segments passed 0.06–0.66 blocks away.
- Stationary zombie measured displacement was zero while stored `getPosDelta()`
  was `(0,-0.0784,0)`, incorrectly raising/stretching the corrected box. Standing
  player position was feet +1.62, but `getHeadPos()` was 0.1 lower (head attachment).
  The opt-in diagnostics worked live; the user did not accept a gameplay change.

### Fixed

- Server-teleport live fix: after native `Player::$teleportTo`, clear the shared
  aim/inaccuracy ring for the server player and ignore record capture until the
  first auth input with `HandledTeleport`. Pending shots use current server feet /
  eye height / rotation. A 100-server-tick timeout (about five seconds) bounds a
  lost confirmation; life/world/dimension cleanup clears the wait as well.
  Immediate server fallback and first-shot STAND versus Java's possible stale
  xOld midpoint / cached teleport MOVE are explicit user-approved differences.
- Movement-inaccuracy live fix: user chose the latest two received auth positions'
  difference at the existing `prepareRound` point, zero with fewer than two records.
  Standing ground gravity residue no longer selects MOVE; threshold 0.05 and aim /
  sneak / move / stand order are unchanged. The native-motion alternative remains
  compiled, named and uncalled, with its 0.0785/platform caveat explicitly marked
  unverified live. Projectile inheritance remains zero as in `751b261`.
- Shooter-velocity live fix (no version bump): retain the full-real-Bedrock-motion
  inheritance calculation compiled in a named `[[maybe_unused]]` function, but
  never call it. The user-approved interim adds zero inherited velocity, removing
  walking/flight-correlated bullet deflection. This is not Java jump/gravity or
  impulse emulation; those contributions are also zero pending a decision.
- Live fix of unaccepted 0.4.14 (`f56310a`): BDS crashed on player join in
  `ReceivedAuthInput::detour`. The auth-input override receives a secondary
  `NetEventCallback` subobject pointer; use LL's `thisFor<NetEventCallback>()`
  before `_getServerPlayer` to avoid dispatch through the wrong vtable. Version
  stays 0.4.14; acceptance was pending at that fix (accepted above). Repository hook audit found no
  other secondary-base virtual hook incorrectly accessing derived `this`:
  client inventory handlers' `NetEventCallback` is on the primary-base chain;
  secondary app-focus hooks only update independent state and call `origin()`.
- User-approved per-round aim reads the latest two **received** auth inputs before
  Bedrock queues their movement: midpoint after conversion to feet + Java pose eye
  height, latest pitch/yaw without clamping or position/rotation sanity fallback.
  Burst/delayed rounds resolve fresh input; no-record fallback uses current server
  feet/rotation. Packet-anchor assumption is isolated in `gun::authInputFeet`.
- All existing target fixed-box tests use measured prior-PRE displacement, not
  stored physics motion. Unique-id history is capped at 4096 actors, replaced each
  checkpoint (dropping despawns), dimension-checked and cleared at world end;
  missing history uses zero. Input rings clear on life/world/dimension changes.

### Added

- Budgeted once-per-server-arming thread comparison (`phase=threads`), raw latest
  two auth positions, native player/feet positions, derived auth feet/eye height,
  auth client/receipt ticks and shoot-packet client tick. Candidate lines identify
  the actual measured gameplay box; client arming/stopping gives chat feedback.
- Opt-in spawn lines report the inherited vector actually added, and the exact
  captured inaccuracy movement vector, its speed and selected spread value. The
  sample travels with each prepared round, not a fresh spawn-time motion read.
- Inaccuracy source is now `auth-input-difference`; spawn diagnostics explicitly
  report STAND/MOVE/SNEAK/AIM/LIE type, captured sample count (0/1/2), and spawn-time
  native-motion speed for comparison. The inaccuracy fix added no hook; the later
  teleport hook is described above. Diagnostic limits are unchanged.
- Budgeted teleport mark/ack/timeout events, native server tick/target and ignored
  packet count; spawn `teleportPending`, `teleportWaitTicks`, `originSource` and
  `authRecordSamples`. Events can precede a shot and share the existing line limit.
- `docs/HIT-0.4.14.md`: Java citations, queue/locks, phase relation, exact added
  fields, pending live evidence and test checklist. Synthetic tests cover input
  receipt/lifecycle, origin, unclamped rotation, measured boxes and delayed rounds.

### Notes

- Supplied 03:48/03:49 live logs show all four recorded thread IDs equal and
  support auth `mPos = feet +1.62` for the sampled poses. This is observed evidence,
  not a guarantee for all native scheduling/poses. The separate input-store lock
  assumes no thread equality; no shooter lock is taken in the receive hook.
- Java inheritance adapter (A) remains unimplemented. B now uses the user-approved
  receipt-phase difference: Java samples at server player-tick END, while zero or
  several packet arrivals may occur in one server tick here. Java's `shootOnce`
  selects inaccuracy before registering its cycle; our existing preparation/capture
  relation is preserved, including reuse within one burst. No identical sampling
  claim or extra Java-config toggle is introduced. Details: `docs/HIT-0.4.14.md`.
- User reports 0.00-degree fire-time yaw difference across 48 shots after auth-input
  alignment; 03:49 airborne movement still gave 7/16 hits at about 15 blocks with
  approximately one-degree native-motion inheritance deflection. These were
  pre-fix results; the subsequent user acceptance is recorded above.
- `/tp`, pearl and chorus coverage passed live; arbitrary plugin paths remain
  unverified. Rapid consecutive teleports lack ack-ID matching; rubber-band corrections
  and mount/dismount jumps remain known differences. No distance heuristic or
  separate inaccuracy history was added. See the teleport section in `HIT-0.4.14.md`.
- Spread/RNG implementation, bullet scheduling, damage and the
  16-trigger/64-line/400-tick budgets remain unchanged. The thread
  line consumes one of the 64 lines. Matching client/server versions are required
  by the extended shoot packet. 0.4.14 live acceptance is recorded above.
- Server/client Release builds passed; **368 tests / 937,151 assertions** passed.
  Client Release configuration left active. UTF-8 without BOM and whitespace
  checks passed; no push, deployment or game launch.

## [0.4.13] - 2026-10-31

### Accepted 0.4.12 — user-tested

- Local LeviLamina BDS (0.4.12 server) + 0.4.12 client, automation and hands-on,
  2026-10-30/31; user accepted. Colt Python rapid fire, AK47 AUTO and M16A4 BURST
  overlap up to four shoot sounds; user confirmed overlapping tails with unchanged
  non-positional playback.
- Python, AK47, M16A4 and Kar98 fire/bolt/reload normal. Python still warns once
  on reload and loads 0→6 without a false `+1`; AK47 tactical 14+1→30+1.
- No client warnings/errors or per-shot logs; world leave/rejoin without crashes.
- Client private memory: 2940 MB in world → 2962 MB after four guns → 2987 MB
  after six more full-auto guns (about 4 MB/gun including models/textures/animations).

### Added

- Read-only, off-by-default `/tacz hitdiag server|client <shots>` admin commands:
  1..16 accepted triggers, 64 diagnostic lines per side per arming, 400-tick expiry;
  0 stops. Server observation is scoped to the issuing player and level; client
  arming travels only to that player and is scoped to its local world session.
- Per-pellet origin/rotation/motion and first/subsequent segment timing; candidate
  raw/native-motion/measured-displacement boxes, segment distances and clip results.
  Two bounded fixed-phase position snapshots distinguish missing history from zero.
  Client logs native crosshair pick, eye and view at the local shot site.
- Synthetic budget/history/midpoint/segment-distance tests; Java/LL source findings,
  exact log schemas and live comparison procedure in `docs/HIT-0.4.13.md`.

### Notes

- No hit, spawn, spread/RNG, movement, collision or damage behaviour changes; no new
  native hooks. Existing diagnostics remain. Line exhaustion can truncate pellets
  or candidates; native picking has its own reach and update timing. Observed
  previous positions and Java-origin estimates do not establish native phase parity.
- 0.4.13 diagnostics live-tested (results recorded in 0.4.14 above); no gameplay
  acceptance claimed. This release diagnoses rather than fixes strafing misses.
  Stage 5 records bullet holes and client bullet-simulation dependencies.
- Server/client Release builds passed; 347 tests / 936,656 assertions passed.
  Client Release configuration left active; no push, deployment or game launch.

## [0.4.12] - 2026-10-30

### Accepted 0.4.11 — user-tested

- Local LeviLamina BDS + 0.4.11 client, LeviHeadlessInput plus hands-on; user accepted.
  SPAS-12 BURST: 8 pellets/no bolt; SEMI: 8 then bolt at 0.34/0.54 s.
- Super90 (`sfms:super90m2`): 4 pellets; final script shootOnce(false) gives 8
  in one pull then empty. db_short SEMI: 16; BURST: 32, both barrels emptied.
- M1887s: ten rapid pulls give five volleys, alternating ~330/620 ms intervals.
  Mantis Blade swings 1–2: 7 each; third: 4 + 10 from tick_heat.
- Colt Python: ~336 ms pull-to-shot, matching the accepted delayed-branch quirk
  (Java ~200 ms, ours ~300 ms, pinned by tests). No-return start_reload live fix
  proceeds as Java, warns once; tactical 4→6 and 5→6 hand-confirmed.
- M16A4 BURST 3 / SEMI 1, AK47 AUTO ~100 ms, Kar98/M870 bolt/reload passed;
  no script errors.

### Fixed

- Local gun sounds now use lazy bounded memory aliases with Java's per-owner,
  per-logical-sound FIFO limiter: shoot/keyframes 4, hit 1, default 2. Categories
  share aliases for the same id; inactive voices are pruned before oldest eviction.
  Control replaced tails; name-only experiment failed; alias B was user-accepted
  with Colt Python/AK47/M16A4 overlap and unchanged non-positional playback.
- Match Java's one temporary base sound: reload/inspect/draw/put-away stop it;
  shooting stops inspect by logical name; keyframes never replace it. Five-tick
  END cleanup handles inactive/dead/replaced owners; leave/disable stop all voices.
- Open-bolt reload progress log no longer displays a false chamber `+1`.
  Log text only; other `+1` log already uses hasChamberedRound.

### Notes

- Experiments/environment switch and sound-overlap logging removed. Shared Ogg
  bytes remain per sound id; unknown engine per-alias memory cost needs live
  measurement. Zero/unlimited remains a pure limiter feature, unreachable through
  fixed 1/2/4 categories; the bounded adapter explicitly rejects zero.
- Synthetic tests and `docs/SOUND-0.4.12.md` cover categories, aliases, cleanup,
  Java stop sites and the pending production live checklist. Volume-squaring,
  remote shoot_3p and silencer gaps remain unchanged. Full 0.4.12 acceptance pending.
- Server/client Release builds passed; 343 tests / 926,238 assertions passed.
  Client Release configuration left active; no push, deployment or game launch.

## [0.4.11] - 2026-10-30

### Accepted 0.4.10 — user-tested

- Local LeviLamina BDS + 0.4.10 client, driven by LeviHeadlessInput. TACZ Kar98:
  empty clip load 4+1 at 2.81 s, finish 3.01 s (params 2.78/3); tactical
  2+1 → 3+1 → 4+1; interrupted tactical stops after the current round at 2+1.
  Empty clip reload ignores interruption, as its Java script does.
- ClassicR Kar98: empty clip at 2.84 s, chamber 3.59 s (4+1), finish 3.79 s;
  tactical one-by-one and interrupted tactical 2+1 passed. Empty reload interrupted
  at 1.5 s ends at 2.38 s still empty (script's 0.8 s ending_empty branch).
- Bolt cycling unchanged on both Kar98s. M16A4, SPAS-12 and FN Evolys reload,
  bolt and fire-mode switch normal; state-machine getAttachment without errors.
  No script errors on either side; user confirmed acceptance.

### Added

- Lua shoot dispatch with default shootOnce; independent concurrent shot tasks,
  immediate first cycle, optional ammo consumption and call-time burst/bullet/
  inaccuracy snapshots. Reuses the authoritative per-round bullet path.
- safeAsyncTask and shoot timing APIs with FiguraMC LuaJ numeric/boolean argument
  coercion; strict boolean callback returns. Java float-second compensation and
  delayed-branch quirks retained. Maximum 256 tasks per player; lifecycle cleanup.
- tick_heat dispatch after bolt and before publication, including guns without
  heat data. Missing hook defaults to no-op; heat APIs/cooling remain deferred.
- Parameterized manual helpers in tools/e2e (Temp originals untouched), synthetic
  scheduling/dispatch/ordering/hold/cache/heat-flow tests and docs/SHOOT-0.4.11.md.

### Fixed

- Live-test fix: keep reload started when start_reload returns nil/non-boolean,
  is a non-function, or throws, as Java's exception skips the refusal reset.
  Strict checks still warn once; only explicit false refuses. Pre-error ammo,
  chamber, cache and bolt-timestamp mutations persist. Fixes Colt Python's
  no-return start_reload; start_bolt and sound concurrency are unchanged.
- Clear shared script cache unconditionally on selection changes, as Java draw
  initialization does. Bolt/reload/shoot scripts cannot see the previous gun's
  cache after switching. Remove stopReload's non-Java cache clear (including
  missing gun data); cancellation retains cache. Draw resets heatTimestamp to -1
  then wall time; each accepted pull refreshes it.
- Previous-shot getter follows executable Java (previous raw timestamp + wall
  base), not misleading reset-to-minus-one Javadoc. First shot after draw sees
  base - 1; subsequent calls see the previous accepted/adjusted timestamp.

### Known differences

- Task pumping intentionally remains once per player/server tick, without a new
  native hook. Java pumps at both START and END (unevenly spaced checkpoints):
  burst rounds can advance at END, and repeated delay subtraction makes async
  callbacks expire earlier. At steady 20 TPS, allow roughly one tick (50 ms)
  extra for an already-queued burst round, and about 150 ms for a requested
  1-second one-cycle delay; delay-dependent skew is not universally bounded by
  one tick. The phase-contract test pins an example at 300 vs 210 ms.
- Protected script failures warn once and stop the call/task, rather than
  propagating. Async item identity uses selection generation/slot/gun ID, not
  native stack IDs: switching away and back cancels firing. Async tasks survive
  switches, with detached original-item state and shared player timing/cache.
- Pending shot tasks still block shoot/reload. Client prediction is unchanged
  (Java also predicts only one data-defined burst per pull). Heat, calcSpread,
  real melee, TB23 inventory-direct shooting and third-person events remain
  deferred. 0.4.11 awaits live acceptance.

## [0.4.10] - 2026-10-30

### Accepted 0.4.9 — user-tested

- Local LeviLamina BDS + client, partly headless-input-driven: M870 bolt repeated
  over ten times (feed/finish 0.32/0.57 s); empty shell reload 0+1 → 1+1 → 2+1;
  firing interrupted after the current shell, without firing the interrupting press
  (Java behavior). CCRP M1887 long 0.59/0.69 s; ClassicR Kar98 total-time bolt
  1.29 s without script errors (reload not tested); SPAS-12 SEMI 0.34/0.54 s
  (BURST untested, 0.4.11). AWP default bolt 0.94 s and zero-action M107 passed.
  User confirmed feel and bolt animations look right.

### Added

- Read-only getAttachment(type) for gun logic and animation scripts, through one
  pure helper: this side's allow_attachment_types guard, exact enum names, typed
  Attachment<TYPE>/tag/AttachmentId NBT and Java ResourceLocation.tryParse rules.
  Unknown gun data, disallowed types or invalid/missing NBT return tacz:empty;
  builtin_attachments are not substituted. No attachment installation or NBT writes.
- Gson allow-list aliases accept exact serialized names and enum toString names;
  numeric entries become null, while booleans and non-array lists still fail.
  Existing ordinary-string primitive coercion and other enum lists are unchanged.

### Fixed

- Match FiguraMC LuaJ boolean-parameter truthiness in six registrations:
  gun logic setAmmoInBarrel; animation findIdleTrack, runAnimation,
  setAnimationProgress, adjustAnimationProgress, setShouldHideCrossHair.
  Only nil/false coerce to false; even 0 is true. This unblocks the Kar98 empty
  clip-load call passing consumeAmmoFromPlayer's numeric result, preserving Java's
  zero-stock chamber=true quirk. Hook return-value checks remain strict.
  See `docs/ATTACHMENT-0.4.10.md` for citations, tests, caller scan and acceptance.

## [0.4.9] - 2026-10-30

### Accepted 0.4.8 — user-tested

- AWP/M700 automatic bolt with trigger released or held, no extra held shot,
  fire/reload exclusion during bolt, zero-action M107/M109 without wedging,
  correct ammo on mid-bolt switch, and no fake bolt on staged M870/Kar98 passed.
  AK47, respawn, dimension change and rejoin passed. The finish→immediate-fire
  latch wedge fixed in 1423ce3 passed retest.
- Empty magazine was not separately reported; logs show empty reload after
  bolting without repeated bolts. No stronger acceptance claim is made.

### Added

- Lua start_bolt/tick_bolt dispatch with per-hook Java defaults and strict
  function/boolean checks; getBoltTime and adjustBoltTime on the script API.
  Server sets the timestamp before start, writes adjusted timestamps back and
  commits start-hook ammo/chamber mutations even when it returns false.
- Hook failures warn once per gun/hook and stop instead of throwing out of the
  server tick, the existing reload-style error-policy divergence. VM-local
  instruction budgets retained; inherited/functional module lookup is protected.
  See `docs/BOLT-0.4.9.md` for the dispatch, scratch pack scan and live checklist.

### Removed

- 0.4.8 script-bolt staging rule and client query VM; the client no longer inspects
  gun scripts. Per-frame latch observation and once-per-completed-tick auto-bolt
  remain. Kar98 reload awaits getAttachment (0.4.10); SPAS-12 BURST/Super90 await
  Lua shoot/shootOnce (0.4.11); inventory-fed TB23 remains later work.

## [0.4.8] - 2026-10-29

### Accepted 0.4.7 — user-tested

- Auto cadence, held semi, burst, reload→fire, draw→fire, refused reload recovery,
  ADS sensitivity/sprint and death/respawn passed; this also accepts 0.4.6's
  previously untested respawn full sync. Immediate fire→R does not reload, slightly
  later works, matching Java. AK47 magazine reload is not interrupted by firing.
- M870 could not be tested: after one shot the full magazine/empty chamber needs
  scripted bolting, deferred to 0.4.9. Recorded lock sessions had acquisitions
  283/211/22, timeouts 3/4/4, maxHeldMs 5592/4524/2053; no recovery override added.

### Added

- Java default manual bolt: separate feed/action times, one-round chamber transfer,
  exact -1 feed fallback, zero-action support and inventory-fed/creative feed rules.
  Server validates an empty BoltPacket, commits through the existing NBT path and
  blocks shoot/reload while bolting. All eight shooter keys now publish using the
  unchanged revision-1 transport to self and trackers.
- Client bolt lock/latch, automatic cycling once per completed real client tick
  from frame(), and NEED_BOLT fallback. Bolt sound uses "bolt" and state-machine
  input uses Java's "blot"; no invented clip or animation-duration permission.
- Runtime GunLogic hook-presence query on each side's own VM; temporary 0.4.8
  staging skips guns declaring start_bolt or tick_bolt before any client lock,
  latch, request or presentation. Lua bolt/getBoltTime exposure arrives in 0.4.9;
  attachment/shoot dispatch remains later. Generic installed-pack bolt report and
  synthetic timing/precondition/latch/staging tests; see `docs/BOLT-0.4.8.md`.

- Live-test fix: observe the bolt latch every frame before shooting, preventing a just-chambered round from being fired unseen by the latch; bolt attempts remain tick-gated and latch-clear conditions are unchanged.

### Removed

- Accepted 0.4.7's temporary `[lock]` diagnostic/counters; the Java lock remains.
  No refusal acknowledgement, correlation token, server fire-select bolt guard or
  extra death cancellation. Existing transport/tick-phase differences remain.

## [0.4.7] - 2026-10-29

### Accepted 0.4.6 — user-tested

- Reload animation/ammo, magazine reload continuing after fire attempts (matching
  Java), full/no-reserve refused reload leaving firing available, sprint→fire,
  world rejoin and dimension change passed. Join/dimension full-sync logs were
  present; integrated self runtime IDs matched (`1=1`, `self=true`), with zero
  rejected, absent and stale packets in session summaries.
- Respawn full sync was not live-tested (no death), not a failure.
- Single-player Esc pause lets the animation finish without refilling ammo while
  the world is paused, matching Java without Open to LAN. Accepted unchanged;
  no pause investigation or fix in this version.

### Added

- Java client state lock with Shoot/Draw/Reload acquisition, predicate observation,
  250 ms unobserved-operation timeout and authoritative completion gates on real
  client ticks. Bolt/Melee predicates are ready for later producers. The local
  fire-rate cooldown remains the cadence clock, not the authoritative lock.
- Shoot/draw/melee cooldown getters and synced aim production: seven keys in full
  snapshots, protocol revision 1 unchanged; bolting stays unproduced. Reload
  validation now shares the translated shoot-cooldown getter. Burst min_interval
  conversion now uses Java float multiplication before truncation.
- Temporary world-end `[lock]` acquisition/timeout/max-held summary, to be removed
  after acceptance. See `docs/SYNC-0.4.7.md` for semantics and the live checklist.

### Changed

- Limit reload-cancel packets and animation triggers to one per real client tick (Java ShootKey tick cadence), using an atomic tick counter; shooting stays frame-driven and no per-press latch is restored.
- Reload, fire-select and inspect use the generic lock; shoot checks pending
  non-shoot predicates and synced draw/melee/reload, retaining predicted burst
  presentation. Gameplay no longer follows the local draw-animation guard.
- Mouse sensitivity and client sprint suppression read synced aiming progress and
  aiming intent. Local FOV, gun pose, camera recoil and crosshair remain predicted.
- Java-style refused reload: no server reply and no animation cancellation on
  timeout/synced idle. Explicit user interruption remains; pack state machines
  retain access to synced reload state. No synthetic cancel-history latch.

### Removed

- 0.4.6's temporary refusal send and all `[sync]` diagnostics/counters. Decode
  validation, session rejection and entity-store lifecycle remain.
- No bolt implementation, StartTracking hook or publication-phase change. Existing
  translated-clock, burst-remaining, player-only and fixed-schema differences are
  documented; live 0.4.7 acceptance and respawn full-sync testing remain pending.

## [0.4.6] - 2026-10-29

### Added

- Java-style entity-scoped shooter sync: one revisioned packet, eight fixed typed
  keys/defaults, whole-packet validation, full/dirty snapshots and a session-scoped
  client entity store. Synthetic codec, change/routing and lifecycle tests.
- Queued full self snapshots on join, respawn and observed dimension change;
  change-only publication to the owner and native entity trackers (owner excluded).
- Temporary low-volume `[sync]` acceptance diagnostics: full snapshots, first apply
  (or first absent entity, including runtime IDs), rate-limited decode rejections
  and a world-end summary. Remove these diagnostics after acceptance.

### Changed

- Reload state (including countdown) and sprint time now use the common store and
  end-of-shooter-tick publication; retire the dedicated reload/sprint packets.
  Existing local fire timing, predicted ADS, reload request/cancel/250 ms recovery
  and authoritative sprint-zero gate remain; remote values have no consumers yet.
- Deliberate staged differences from Java: fixed IDs/revision instead of registration
  handshake; player-only producers; current pre-native `ServerLevelTickEvent` phase;
  StartTracking full initialization deferred to stage 8. Temporary immediate self-only
  reload-refusal reply stays until 0.4.7's generic lock/no-reply port. Reserved keys
  are neither produced nor consumed. See `docs/SYNC-0.4.6.md`.
- In-game acceptance is pending; no game launch, deployment or push in this change.

## [0.4.5] - 2026-10-29

### User-tested 0.4.4

- All passed: fast horizontal, vertical and diagonal turns basically match Java
  with View Bobbing ON; OFF behaves the same. Arms follow the gun during ADS,
  firing, reload and put-away while turning, without misalignment.
- No opening sway on world entry or respawn. Riding, third person, main menu
  and world re-entry remain normal.
- `2026-10-29.4.log`: 1,203 `[turn-inertia]` lines, 1,130 `capture=hit`
  (View Bobbing ON), 73 `capture=fallback` (OFF), `rejections=0` throughout;
  no `[tacz]` errors or "First-person gun render failed".

### Removed

- Accepted 0.4.4's temporary `[turn-inertia]` diagnostic, counters and diagnostic-only
  sample/capture fields and residual-angle helper. Inertia and capture behaviour
  remain unchanged; matrix behaviour checks are retained.

## [0.4.4] - 2026-10-29

### User-tested 0.4.3

- All passed: sprint then hold fire stops sprint without flicker and fires after
  recovery; held semi-auto fires once; release resumes sprint. Normal firing,
  ADS, reload, sneak+sprint and switching remain unchanged.
- `2026-10-29.3.log`, 11:13:27: `stopIntent=true sprinting=false
  sprintTime=0.110162`, then `0.000000` 150 ms later.

### Added

- TACZ root-node view-turn inertia, after animation evaluation: fixed half-step
  bob per client tick, interpolated lag, tanh-limited translation and quaternion
  postcomposition. One immutable effective pose feeds gun, constraints and arms;
  rigid/CPU caches also invalidate on turn inertia, independent of animation revision.
- Temporary `[turn-inertia]` acceptance diagnostic, at most once per second while
  turning or after capture-state changes: tick view, frame lag, limited offsets,
  diagonal residual angle and capture hit/fallback/rejection counts. Remove after acceptance.

### Changed

- Bedrock adaptation (approach A): capture the hand matrix before native turn sway,
  keep hand-bob suppression, validate callback/world/client/player/camera/stack/top/depth,
  then draw from that base without modifying the native parent. Retain Java's raw
  diagonal residual after the hand-camera quaternion: base · projection correction ·
  H · C · placement. View Bobbing OFF still gets root inertia and C via current-top fallback.
- Deliberate 2a divergence: initialize bob to current view on world entry, player
  replacement and respawn rather than Java's zero initialization. Continuous yaw
  uses shortest observation deltas and common rebasing; no teleport/distance reset.
  Confirmed Java death/sleep gates are retained. Typed head-yaw interpolation while
  riding and camera-entity identity gating are implemented; live tick/render phase,
  component availability and render-backend capture consumption still need acceptance.
- See `docs/TURN-INERTIA-0.4.4.md` for Java/axis/order evidence and runtime checks.

### Removed

- Accepted 0.4.3's temporary `[sprint-server]` diagnostic and `sprintDiagnostic` state.
  Sprint gameplay, transport and authoritative recovery remain unchanged.

## [0.4.3] - 2026-10-29

### User-tested 0.4.2

- Sprinting then holding fire still flickers/retries sprint and never fires until
  something else interrupts sprint. The arm correctly leaves the run pose.
- Normal firing, ADS, reload, sneak+sprint and switching guns while sprinting pass.
  Held semi-auto retry could not be tested because sprint firing was blocked.

### Fixed

- Send change-only held-trigger stop-sprint intent to the authenticated player's
  existing server ADS/reload sprint policy; validate alive/non-spectator/main-hand
  gun, stop sprint immediately and reject native re-entry through the same hook.
  Clear intent on release, selection, death/respawn, dimension/player replacement,
  world exit and disconnect. ADS release cannot clear held-fire suppression.
- Correct 0.4.2's transport assumption: Bedrock client sprint suppression is not
  Java's vanilla STOP_SPRINTING command. This extra intent packet is a transport
  difference only; server native sprint still drives recovery, authoritative sync,
  shot rejection and animation. No client timer prediction or shooting override.
- Add temporary change-only `[sprint-server]` diagnostics (intent, native sprint,
  timer-positive edges), to be removed after acceptance. In-game firing/flicker
  and held semi-auto acceptance remain pending.

## [0.4.2] - 2026-10-29

### Confirmed — 0.4.1 user acceptance

- With View Bobbing ON, walking no longer sways the gun in hipfire or ADS
  when not turning the view. World bob and vanilla items still bob.
- Put-away/switch, third person, menu and world re-entry remain unchanged.

### Fixed

- Holding the shoot key with a main-hand gun stops sprinting through the existing
  client ADS/reload input, state and packet gates, matching Java TACZ. Native
  sprint state continues to drive Lua run/end/walk/idle poses; no animation override.
- Track server-authoritative sprint recovery using real elapsed seconds and the
  held gun's `sprint_time`. Sync changes to the owning client like reload state;
  both sides refuse shots while the timer is positive, without client timer prediction.
  Rejected attempts remain retryable while held, including semi-auto.
- Awaiting in-game acceptance for sprint firing and animation transitions.

## [0.4.1] - 2026-10-29

### Fixed — gun sway with View Bobbing ON

- Suppress native hand-pass `LevelRendererPlayer::bobView` while the published
  displayed item is a gun in the active world, including put-away animation,
  matching Java TACZ. This call bobs the world matrix our gun is drawn on;
  level/world bob remains native. No camera-mode or successful-draw gate.
- Remove the temporary log-only bob research hooks and draw diagnostics.
  Hurt bob (`bobHurt`), camera setup, Camera Shake/camera-bone gating and
  GunHurtBobTweak remain untouched.
- Awaiting in-game acceptance for the sway fix and native bob regression checks.

## [0.4.0] - 2026-10-28

Phases 1–3 complete. No code changes; version metadata and roadmap only.

### Confirmed — 0.3.34 user acceptance

- All 7 in-game items pass: pack override sounds, 5.7x28 icon, coloured ammo
  titles, TWX reload script and the new stack limits match Java.
- Item names follow the game language after switching (several guns checked).
- B93R second magazine during reload: the user sees no difference from Java;
  the known issue is closed.
- The 7.62x39 "copper shell" name seen in Java belongs to a different ammo,
  `tacz:762x39copper` (ClassicRCCRP, used by classicr mk47, white title). The
  default `tacz:762x39` is `§e7.62x39mm 步枪弹` (yellow) in its own lang file; both
  resolve correctly.

### Changed — roadmap phase ownership

- Phase 1 (AK47 single-player) done. Other players hearing gunfire (`shoot_3p`
  broadcast) moves to phase 8 (server).
- Phase 2 (multi-pack) done. Guns that depend on unimplemented mechanics are
  handed to phase 4.
- Phase 3 (items) done. Held/dropped item appearance merges into phase 7
  third-person rendering (same world-space renderer).
- Fire volume stays 0.8 (Java local 0.64); the user hears no practical difference.

## [0.3.34] - 2026-10-28

### Confirmed — 0.3.33 user acceptance

- Container shift quick-move now shows the native flying icon for both guns and
  ammo. Rejoining the world keeps per-gun ammo counts (17+1 and empty0, two guns).
  Gun NBT immediate update and gun drop pass regression after the 0.3.32 balanced write.

### Changed — gun-pack same-path override order (Java alignment)

- Keep the native directory enumeration order of installed packs; only the
  pack-list sort was removed (in-pack file lists stay sorted). The user's Java
  instance confirms the same order C→D→T→R→M. Server and client share one loader.
- Add `ResourceLookup` {Direct, Listed, ListedStack, ResourceStack} and route each
  consumer by its Java category: sounds, gun/ammo display, data index and Lua use
  the last pack (Listed); geo models, Bedrock animations, PNG textures and
  gunpack_info use the first pack (Direct). A selected file that fails to open or
  parse never silently falls back to another pack. No pack/path/namespace special cases.
- Language files merge per key within each namespace through the Forge
  ResourceStack order. Cross-namespace duplicate keys follow a documented port
  policy (Java leaves this to HashMap iteration): the namespace named by the key
  prefix owns the key; otherwise the lexicographically last namespace wins.
  Reproduces the user's four Java names, e.g. `§e5.45x39mm 步枪弹`, `§b8mm 毛瑟 步枪弹`.
- Ammo tooltip titles keep the translation's own § colour (5.7x28 is orange,
  matching Java); gun titles and custom names are unchanged. The pack footer still
  resolves from the AmmoId namespace.
- Intentional behaviour changes from the newly selected files: 5.7x28 stack
  limit60→50 and 7.92x57 36→30 (5.45x39 stays60); existing over-limit stacks are
  not truncated, migrated or rewritten, only new merges/splits/give use the new limit.
  `tacz:xmag_reload_logic` now resolves to TWX's script (18 default-pack guns,
  102 registered guns in total). Audible source changes: ak47_shoot, hk416d_shoot,
  hk416d_reload_end and two scar_h inspect sounds now come from ClassicRCCRP;
  the 5.7x28 slot icon follows ClassicRCCRP's display to the classicr PNG.

### Added — pack resolution audit tool

- `xmake run tacz-pack-resolve <gunpacks> <out.json> [--reload-script id]` loads
  the production registry and reports every duplicate path with all four lookups,
  the consumer's choice, source pack, byte size and FNV-1a-64, plus derived ammo
  limits/icons/tooltips and language sources. Installed packs: 429 duplicate paths,
  100 with different content; all 7 Java evidence items pass
  (`docs/PACK-OVERRIDE-0.3.34.md` §14, CSV alongside). A Lua VM probe ran the TWX
  script for 102 guns × 6 reload/cancel scenarios with no warnings (not in-game acceptance).
- Rule tests use synthetic fixture packs only. In-game listening/icon/reload
  regression for the new DLL is pending.

## [0.3.33] - 2026-10-28

### Upgraded — LeviLamina 26.51.9

- Pin the SDK and both tooth LL dependencies to26.51.9; upstream selects
  bedrockdata v26.51.1-server.12/client.12. All existing hook signature/layout
  assertions pass unchanged. The upgrade was built/tested and committed separately.
- Note ClientSkin/ClientSkinSystem/ActorResourceDefinition availability for the
  later skin stage; do not use new skin APIs yet. Keep the descriptor bridge:
  ItemDescriptor copy/move constructor thunks and Item::buildDescriptor are still absent.

### Fixed — container quick-move flying icon ABI

- Native caller0x55689c7→callee0x5568a30 in1.26.51.01 passes **7** arguments:
  context/client/FlyingItem/x/y/scale/int zOrder. Both SDK versions incorrectly
  declare an extra transparency before scale. The old hook read zOrder23 as a
  subnormal float (~3.2e-44), drew16*scale≈0, and suppressed origin.
- Use a proven7-argument detour AND trampoline, taking only the SDK symbol's
  address through a corrected function-pointer type. Preserve the SDK declaration
  assertion and separately assert the native detour type. No RVA-installed hooks.
- Reuse native quintic-eased x/y/scale unchanged;16*scale slot size and constant
  alpha1 match the native flat-item call. Invalid/nonfinite coordinates or scale
  outside[0.1,16], missing identity/texture or failed draw fall back to native.
  No PNG/blend experiments or changes to normal/cursor/tooltip icon routes.
- Add regression tests for scaled slot size and rejected parameters, including
  the exact integer23-as-float failure. Player inventory without native flying
  animation remains expected. New in-game animation/layering checks are pending.

### Confirmed — 0.3.32 user acceptance

- Both scenarios pass: full inventory + ground-ammo reload, and no-ground
  fire30 then reload with immediate backpack decrement. Keep the accepted gun
  balanced write, real-time gun-slot packets and native ammo pickup unchanged.

## [0.3.32] - 2026-10-28

### 0.3.31 user results / corrected root cause

- No-ground reload now works: fire30, reload, backpack60→30 immediately. Full
  inventory + ground ammo still alternates between a stale reduced count and60;
  ground consumption is always correct. Log `2026-10-28.3.log`,02:03:54–02:03:59.
- The missing refill is NOT an mLastSlots baseline problem. First extraction
  sends60→35 and the client applies it. The subsequent gun NBT rewrite (slot2,
  count1→1,forceBalanced=false) leaves a pending transaction; pickup35→59→60
  remains pending too. Own-menu slotChanged is suppressed and cannot rescue it.
- Native disassembly: transaction groups include item/aux/NBT, so old-gun−1 and
  new-gun+1 do not cancel. Pickup's matching ammo +N/−N cancels only its own group;
  remaining gun groups block the normal transaction send, then server tick cleanup
  discards it. The next reload starts from server60/client35, leading to native
  mismatch recovery/full content60. See `docs/ITEMS-0.3.32.md` for RVAs/log lines.

### Fixed — balance the server gun rewrite, preserve native pickup

- writeSelectedGun now uses native Inventory::setItemWithForceBalance(...,true),
  rather than setSelectedItem's ordinary setItem(false). Keep the existing explicit
  single-slot gun packet and matching full-stack baseline commit for immediate NBT
  display/drop. No hand-written net IDs, transaction clearing or gameplay changes.
- Retain0.3.31's accepted extraction path. Do NOT add an after-take absolute-slot
  correction: it would mask the display symptom while leaving the poisoned native
  transaction. Native pickup/add/canAdd/survival remainder/creative discard remain
  authoritative; the existing take hook is diagnostic-only.
- Add pending nonzero/gun/ammo group counts to capped action diagnostics; split gun
  samples into their own budget. Determine server/client action labels from the
  actual ServerPlayer component, not isClientSide alone in an integrated session.
- Tests cover the shared native balanced-write call and a clearly labelled balance
  model reproducing NBT1→1 blocking ammo pickup, including consecutive refills.
  Both builds/pure tests do not constitute new in-game acceptance.

## [0.3.31] - 2026-10-28

### Fixed / awaiting in-game acceptance — inventory synchronization boundary

- Preserve the user-verified gun NBT single-slot InventorySlotPacket (immediate
  firing count and gun drop work). Pair explicit sends with a full ItemStack copy
  into only that InventoryMenu::mLastSlots entry, including the native net ID.
  Never initialize an absent baseline by copying unrelated, unsent slots.
- Ammo extraction now uses native setItemWithForceBalance(slot, remaining, true)
  and sends/commits the changed slot immediately. A normal unbalanced mutation
  must not coalesce with the subsequent pickup; sending nothing was user-tested
  and failed even without the ground refill. No full resend or tick correction.
- Give-ammo uses the same balanced mutation and tracked per-slot sends, retaining
  splitting/overflow drop. Give-gun keeps native Inventory::add but removes
  addAndRefresh's full resend; sends/commits only newly occupied slots. No separate
  inventory refund writer exists in the current script API; reload extraction and
  gun writes all pass through these boundaries. No changes to native pickup,
  creative overflow, chest/hopper rules or bridge enforcement.
- Static evidence (1.26.51.01): broadcastChanges compares counts/stacks and copies
  base stack + net ID after slotChanged; ServerPlayer::slotChanged explicitly skips
  its own InventoryMenu. Thus "removeItem notifies listeners, so it must send" and
  "just broadcast own menu" are invalid. Native inventoryChanged/addAction also
  distinguishes forceBalanced. A stale-net-ID rejection or packet-order race has
  NOT been established; final consume/refill packet traces still require gameplay.
- Add opt-in `/tacz rdebug ammosync 0|1` (default off, 256 samples per category,
  repeat 1 to rearm): action/balance, outgoing slot/content/transaction, native
  pickup, vanilla ranged control and client received/applied counts. Diagnostic
  hooks are read-only, session-guarded and signature-checked against 26.51.7.

### Reverted — unnecessary icon alpha experiments

- User confirmed affected cyber_armorer PNG backgrounds are genuinely opaque:
  the alleged black transparency bug was a misread, not an established blend bug.
- Remove icon debug command/state/preRender bypass; remove PackSlotMaterial,
  sprite flush selection/SlotIconMaterial, alpha sampling/helper/test and the
  AlphaUsage ordering change. Restore ui_textured_and_glcolor for all UI images.
- Keep verified continuous dirty redraw, owner/clone re-resolution, cursor/flying
  icons, one flat pass, Default batch and native fallback. No PNG or gunpack edits.

### 0.3.30 user results and correction of earlier conclusions

- User accepted survival partial pickup, creative full-inventory pickup,
  chest/hopper/drag/split and hotbar/inventory/chest/hopper icons after reopening,
  including drag preview (latest supplied log: `2026-10-27.9.log`).
- **Retract the earlier 0.3.29 reload-on-ground "fixed" claim.** Full inventory +
  60 rounds: consume 4 to 56, server picks up 4 to 60, client stays 56. The stack
  limit bridge fixed container capacity, not this consume/sync boundary. Vanilla
  bow/arrows work in the equivalent control experiment. No-send extraction later
  also failed: 60 minus 30 still displayed 60 until interaction/rejoin.
- This release's engine behavior and transparency revert still await in-game
  regression; pure slot-commit/budget tests do not prove native network acceptance.

## [0.3.30] - 2026-10-27

### Part 3 — lean enforcing bridge

- Keep descriptor identity/clone/constructor invalidation, Item/aux/thread/session/
  TTL checks and AmmoId enforcement unchanged. Remove runtime caller maps, histograms,
  return-address/PE-image collection, per-second summary/bridge and exit total dumps.
  Retain one install line and one world-exit error-count line (`stats=off`).
- Resolve the enforcement limit under one cache lock; steady-state world tick
  returns immediately after Item registration. Historical statistics pure fixtures
  move to tests only, not production code. Add explicit validated-limit/native-fallback
  regression tests. No stack policy, creative behaviour or bridge lifetime changes.

### Part 2 — continuous sprite icons and cursor/flying previews

- Keep pack slots dirty on update rather than caching an empty immediate-draw mesh;
  draw on each render using cached renderer/owner/world/base/aux identity. Refresh
  on render if the owner/cache changed. Native clone copies only value sidecar data
  and must resolve its own owner before painting. Unknown identity/failed paint
  falls back native; no blanket placeholder hiding.
- Use one flat sprite pass/material for known slot PNGs, not native item/glint
  passes. The installed vanilla sprite material uses source-over destination alpha
  (OneMinusSrcAlpha rather than DestColor). Preserve RGBA8 and set alpha usage after
  raw-image replacement; log transparent/partial/opaque pixel counts. HUD and tooltip
  keep their existing material selection. Real alpha/persistent screen pixels need testing.
- Cursor-specific inventory_selected_icon controls resolve the controller's active
  cursor SlotData, not the hovered slot. FlyingItemRenderer::_renderGuiIcon uses
  its full FlyingItem ItemStack and native coordinates/scale; missing identity stays
  native. Held/dropped3D appearance remains out of scope.

### Part 1 — vanilla inventory and pickup, bridge limits

- User-tested0.3.29: chest shift-click both ways (including53+60), hoppers accepted.
  The planner's pickup-during-reload acceptance was a misread (corrected in0.3.31).
  Creative full-inventory pickup was
  blocked by the obsolete canAdd adapter (native=true, adapter=false).
- Remove Inventory add/canAdd adapters and the Player::take observation hook;
  vanilla owns capacity prediction, mutation, remainder/sync, creative discard
  and sound. No A2 or replacement per-path patch. Keep /tacz give splitting and
  overflow drops; its command-only insertion helper no longer intercepts native operations.
- Remove redundant outer ItemStackBase max hook: native0x247df40 calls
  getDescriptor (0x247df6f), then the bridge-covered Item virtual getter (+0x320).
- Retain only marked legacy TaczAutoName userdata compatibility; unmarked ammo
  delegates native, real custom names/lore/other NBT remain significant. Otherwise
  old generated-name stacks would not merge with new stacks. Registered tacz:ammo
  limits now come only from the descriptor bridge; legacy vanilla-base identity
  reads remain supported but are outside that bridge's item filter.
- Native-only pickup/creative regression still needs new in-game acceptance.

## [0.3.29] - 2026-10-27

### Changed — A1 descriptor bridge enforces the AmmoId stack limit

- 0.3.28 measurement (log `2026-10-27.6.log`): every `Item::getMaxStackSize(descriptor)` /
  `ComponentItem` read for `tacz:ammo` resolved through the bridge — 20 caller/thread groups
  incl. `ItemStackBase::set`, `isStackable`, `isFullStack`, `FillingContainer` slot search and
  hopper/container/UI/network sites, 0 unresolved, 0 errors; native always 64, AmmoId limit 60.
- The inner getters now return the bridge's AmmoId limit when a validated candidate (same Item,
  aux and thread, within 250 ms) exists; any unresolved read keeps the native value. One switch
  (`EnforceLimit` in `src/nbt/StackLimitProbe.cpp`). Logs print `enforce=true`.
- Expected to fix with the same cause: chest shift-click loss (60+49 / 4 left behind), shift-click
  back to the inventory, hopper jamming once a target stack reaches the pack limit, client/server
  desync when reloading while standing on ground ammo with a full inventory.
  **0.3.31 correction:** the last scenario was never fixed by this bridge; earlier
  reports calling it fixed were incorrect. See the consume/sync investigation above.
- Not changed yet: the older per-path ammo hooks (`Inventory::add/canAdd`, `hasSameUserData`,
  `ItemStackBase::getMaxStackSize`, observe-only `Player::take`) stay until the user test confirms
  the bridge; the probe logging/overhead remains for that test. Icon drawing (empty after
  opening screens, black transparency, drag preview placeholder) is unchanged.

### 0.3.28 user results

- Icons: identity resolution works (`findCollectionIndex` gives `hotbar_items[0..8]`, rendered
  logs on hud/inventory/chest/hopper), but icons vanish after opening a screen, sometimes in the
  hotbar too; transparent pixels show black; the drag preview still shows the placeholder;
  held/dropped ammo still uses the placeholder (3D ammo models are later work).
- Pickup/chest bugs unchanged (expected: observe only). New: hopper stops filling a new slot
  once the target stack is at 60.

## [0.3.28] - 2026-10-27

### Part 2 — descriptor stack-limit probe (observe only)

- Observe ItemStackBase::getDescriptor and Item/ComponentItem max-stack getters.
  Bridge mImpl BaseDescriptor allocation + thread to validated AmmoId/pack limit;
  keep moves on the same allocation, propagate observed InternalItemDescriptor
  clones/descriptor assignments, invalidate observed Item/name constructors.
- This is a bounded250ms, per-world candidate cache, NOT a lifetime proof. Unseen
  constructors/destruction/address reuse and inlined/cross-thread copies remain
  limits. Never dereference cached pointers or change descriptors/Item fields.
- Every inner getter returns its native result unchanged. Once-per-second caller
  RVA/thread summaries record native/would histograms, candidate resolution and
  misses/expiry; world exit prints totals and clears state. Existing AmmoId stack
  getter and custom inventory behaviour remain unchanged; the three ammo bugs are
  not fixed by measurement. Current26.51.7 SDK signatures/sizes checked; older
  26.20.7 source used only to identify candidates, not to copy layouts/signatures.

### 0.3.27 user results / Part 1 — scalar slot index

- Creative pickup matches vanilla; survival scripted pickup accepted. Icons remain
  placeholders: `.5.log` finds correct ancestor collection names, but every callback
  index is1188008220 (0x46CF9F9C), not a slot. Treat the function_ref int as unusable;
  collect names only and use signature-checked UIControl::findCollectionIndex.
  Validate names and reject pointer-like/out-of-range indices; preserve ambiguity
  rejection and world cleanup. Log each distinct scalar index with its source.
- New ammo failures remain unfixed in this measurement release: pickup during
  shooting/reload can leave client counts stale until Q/rejoin; chest→inventory
  shift-click can fail with matching ammo already present; chest53 + inventory60+60
  shift transfer yields chest60+49, inventory60+4, consistent with mixed64/60 limits.
  Do not claim full A1 coverage or change gameplay to hide these failures.

## [0.3.27] - 2026-10-27

### Part 2 — item icon ancestor slot lookup

- Finish the staged ancestor lookup as a separate0.3.27 commit. Walk the renderer
  owner's parent chain (bounded/cycle checked) and resolve the nearest valid slot
  collection through the container controller or local HUD inventory. Preserve
  base/aux validation, ambiguity rejection, owner/world checks and cleanup; never
  borrow a sibling/hovered slot or an outer grid after the nearest scope fails.
- Log ancestor control names, collection/index, selected depth/identity and the
  existing resolve/source/rendered evidence for a few samples per screen. Mojang
  templates bind collections on grid/item scopes; the exact live ancestor names
  and successful icon pixels still need the new runtime logs, not just compilation.

### Part 1 — keep vanilla creative pickup

- User-tested0.3.26 `9966c25`: survival partial pickup and persisted ground remainder
  are correct. Partial pickup has no sound in vanilla Bedrock either: leave it unchanged.
- Per user decision, remove Actor::isCreative hook, its take scope and suppression
  helper. Creative intentionally discards overflow like vanilla; do not preserve it
  artificially. Keep survival's false-with-remainder add contract and native actor
  transaction, with no A2 splitting or post-take correction.
- Keep raw/effective post-take counts, removal/pending-removal state and conservation
  diagnostics. Log actual adds without the canAdd sampling cap. Creative discard
  is separately reported (conserved may be false as intended; accounted includes
  intentional discard). No game-mode, sound or installed-gunpack changes.

## [0.3.26] - 2026-10-27

### Part 1 — partial pickup data loss

- User-tested0.3.25 `f7bd259`: tooltip ammo correct, no observed stacks above60;
  icons remain placeholders. Partial pickup fills a stack but deletes ground overflow,
  including after rejoin. The bool-only fix was insufficient.
- `.1.log`04:45:01/04:45:07 explicitly records add returning false with15/7 left,
  followed by take=true. Missing later add logs were caused by the40-sample cap, not
  evidence of a different overload. Native take's false branch writes back remainder,
  then its creative-mode cleanup discards the local remainder and returns full success.
- Keep the original actor and native partial transaction. A synchronous, player-matched
  ammo-take scope suppresses the creative predicate only after an add leaves a remainder;
  no global game-mode change, no A2 actor split, no corrective packets or spawned copies.
  Log every add inside take, raw post-take count, removed/pending-removal state,
  effective ground count and creative-discard suppression. Full-pickup stale actor
  counts no longer masquerade as conserved ground ammo. Other A1 paths remain pending.
- Native persistence/client-sync acceptance still requires the new in-game test.
  Evidence and remaining risks: `docs/ITEMS-0.3.26.md`.

## [0.3.25] - 2026-10-27

### Interim testing release — A1 pending

- User-approved interim release: ship slot identity, numeric-tag tooltip counts,
  partial-pickup bool correction and give-overflow drops now. A1 max-stack
  unification is NOT complete and continues in the next version. Some operations
  may still stack ammo to64 instead of the pack limit (e.g.7.62x39 above60).
  This known limit mismatch is independent of the fixed partial-add true/false
  duplication root cause; native screen/pickup acceptance is still pending.

### User-tested 0.3.24 / fixes

- `d05b631`:120 ammo gives60+60 and full-stack pickup with free slots accepted.
  Hotbar/inventory icons still placeholders: `.27.log` calls both hooks but every
  render-data copy lacks identity; successful tooltip PNG draws rule out a blanket
  upload/drawImage failure. New slot-update hook resolves complete collection stacks
  through ContainerScreenController (HUD hotbar through local inventory), validates
  base/aux, and associates identity with renderer+owner+world. No category-ID reverse
  guessing or native render-copy mutation; conflicting candidates fail closed.
- Tooltip0/30 had a different cause: SDK integral tags cannot convert to double,
  and the Variant visitor silently returned0. Read concrete scalar payloads instead,
  with native conversion assertions and a pure regression. Test Java's current
  effective chamber for closed/open/manual bolt and effective capacity40→41/41;
  no imaginary chamber added to an empty chamber's max. Attachment gameplay remains
  unimplemented. Add tag-presence diagnostics; keep names live and common-white.
- Keep native line spacing: changing only Font draw padding would disagree with
  the already measured background/clipping. Tooltip ammo picture remains a separate
  drawImage after the font hook locates the ammo line, not an image glyph.
- Native disassembly disproves the provisional all-or-nothing add assumption:
  FillingContainer::add can insert partially and return false with a remainder.
  Player::take uses that false branch to commit the consumed-count transaction and
  reduce the original ground actor. Correct the old adapter's partial-success true
  return. Remove provisional A2 remainder-actor splitting; take now only observes
  actual ground-before/after and inventory gain, preserving native parameters/bool.
- A1 investigation proves descriptor-only max reads bypass the existing stack getter
  in ItemStackBase::set/isFullStack/isStackable and
  FillingContainer::_getSlotWithRemainingSpace/_addResource. The
  shared Item max getter reads mMaxStackSize (+0xa8); descriptor construction drops
  NBT. These 64/60 differences are real, but not the proven direct duplication cause.
  Hopper/container/UI/network/client-prediction paths remain incompletely classified.
  Current custom add/canAdd remain; this interim release does not claim unified limits.
- Give ammo now drops each stack's overflow through native Player::drop, continues
  all split stacks, and reports inserted+dropped; single gun overflow also drops.
  Keep base/aux/meaningful-NBT merge rules, existing UV/origin precision and installed
  gunpacks untouched. Native signatures checked; full SDK function_ref (16 bytes),
  no opaque by-value placeholder or fabricated batch. Sidecar released at world exit.
- New native GUI/partial pickup behaviour still needs in-game acceptance. Evidence,
  implementation tradeoffs and test checklist: `docs/ITEMS-0.3.25.md`.

## [0.3.24] - 2026-10-26

### User-tested 0.3.23 / corrections

- `9fc3404`: HK416D side text no longer z-fights: vertex-position precision/origin
  rebasing accepted as the fix. Preserve it and the accepted0.3.22 UV fixes without
  changing installed gunpacks. Old setgun guns and survival reserve consumption OK.
- Hotbar/inventory still showed placeholders and English names; tooltip missing.
  120 rounds gave only60, and ground ammo would not pick up despite free space.
  `.15.log` has hook-installation lines but no successful icon draw lines: previous
  implementation must not be treated as screen coverage or working stack splitting.

### Item UI and ammo

- Route pack-slot items from SharedMesh/atlas batching to native Default batching,
  allowing the typed common slot-render hook to replace the native icon. Add actual
  batch/entry/identity/upload/paint/fallback diagnostics. Hotbar/inventory/container
  are the intended shared-renderer coverage, **not newly game-verified screens**.
- Resolve full current I18n language through getFullLanguageCode(), per-key locale
  then en_us fallback; cover normal/redacted names and formatted hover text. New
  items no longer store English display.Name. Preserve real custom names, render
  common titles white, strip pack colour codes. Local pack says “步枪弹”, not the
  screenshot's different-version “铜壳弹”; no hardcoded translation replacement.
- Typed, fully-defined RedactableString hover-text hook builds dynamic Java-derived
  tooltip order, colours/HideFlags/current chamber counts and mode-adjusted stats.
  AK47 fixture checks31/31,0(MAX),9,25%,150%,-5.2%. Draw ammo slot image after native
  tooltip text when its marker matches. Cache pack display-name keys by namespace.
- Embed ten unchanged generic strings/locale from authorized TACZ source resources.
  No release jar found locally, so jar-exact provenance is not asserted. Refit Z hint
  retained as Java text only (feature not implemented); Bedrock spacing/fonts and
  #555555 instead of Java #777777 gray remain divergent. Attachments/ammo boxes,
  custom Java sync multipliers and pixel-identical layout are not implemented.
- Give explicitly splits all requested rounds; shared pure merge-first/empty-slot
  insertion plan drives native inventory add/canAdd and giving. Prediction is read-only;
  remaining source rounds preserved. Native NBT comparison ignores only marked old
  autogenerated names, retaining genuine names/lore/other tags. Base/aux/AmmoId must
  match; keep per-ammo1..64 and over-limit fallback64, no forced legacy-base conversion.
  Add native-vs-adapter pickup diagnostics. The old native rejection's exact subcause
  is **not proven by the old log**; new pickup/partial-merge acceptance is still needed.
- All new native hook signatures are compile-time checked. No fabricated batch or
  by-value opaque placeholder; world guards and world-exit image/text cache release.
  Details, evidence boundaries and acceptance checklist: `docs/ITEMS-0.3.24.md`.

### Validation / deployment

- Server and client x64 Release builds passed; **178 tests / 654,221 assertions**
  passed. Only existing SDK hook-macro/u8path warnings; expected Lua negative-test
  exceptions do not represent failures. `git diff --check` passed.
- Read-only installed-pack audit:325 loaded guns/80 ammo, all slot mappings and
  colour-free localized titles valid; give120 sums preserved at every ammo limit;
  installed AK47 Java-default tooltip values match the fixture. Existing UV/origin/
  HK precision regression audit passed. These are offline checks, not native UI proof.
- Deployment-time process checks found the game had closed. Deployed client0.3.24
  without starting/terminating it; DLL/PDB/manifest hashes match, RP11/BP5 exact
  paths and hashes match. Installed gunpacks unchanged. New screen/pickup/font/
  lifecycle acceptance remains pending; BDS work remains last in ROADMAP.

## [0.3.23] - 2026-10-26

### User-tested 0.3.22

- `0d1be46`: Timeless_50 and block_17 slide decals now correct; cz75/glock_17
  magazines, AK47 and other gun regression checks OK. Gun packs remain untouched;
  preserve the fix in this mod's upload compatibility layer. HK416D side text still z-fights.
- Read the specified `2026-10-26.12.log`: its13 mesh-enabled entries are frame
  statistics with builds=0, not packed-position diagnostics. There are no
  `[gun-packed]`/position-format values. Do not report half as runtime-confirmed.

### HK416D precision hardening

- Add per-group binary-grid origin rebasing on far-pivot/narrow-span axes, only
  if it halves worst simulated half-rounding error. Upload p-origin once, restore
  origin in per-draw bone matrix. No authored geometry/inflate changes, global
  depth bias, unsafe float-layout fabrication, extra per-frame mesh rebuild,
  named-bone folding or draw-order changes; arms retain their separate path.
- HK label origin(-.375,0,0): simulated half previously collapsed cube0/2
  .00006249547-block outward separation to0. Now it preserves .00006103515625;
  cube3 preserves -.00030517578125 vs source-.00031125546. Example .25..2-block
  first-person projections retain distinct front depth, including simulatedD24.
  **This is offline proof of precision improvement, not a captured GPU format or
  an in-game HK fix claim.** Actual backend format/HK result still needs acceptance.
- mesh1 now also inspects existing cached meshes when the setting changes;
  log layout slot8/12, origin, and actual decoded positions if raw CPU bytes remain.
  Empty raw data is reported, never forced re-encoded. No need to rebuild just
  to get the format metadata that was missing from the user's run.

### Real category items / names / icons

- BP registers `tacz:modern_kinetic_gun`(stack1), `tacz:ammo`(base64),
  `tacz:attachment`(stack1); no durability/use/charge/vanilla weapon components.
  RP has original schematic fallback PNGs and item atlas. BP/RP versions0.3.23,
  same UUIDs and explicit BP→RP dependency; attachment NBT accessors only.
- `/tacz give gun <GunId>` gives a real item with creative-tab initial NBT.
  `setgun` is now a give-gun alias, no longer overwrites the selected stack.
  `/tacz give ammo <AmmoId> [count=1]` and `/tacz ammo <count>` give real ammo,
  split by the ammo's effective stack limit; counts1..2304. Missing BP/unknown
  identity fails instead of substituting a vanilla item. Legacy GunId/AmmoId
  stacks still read/fire/reload; do not migrate or delete old items.
- Typed dual-side ItemStackBase getMaxStackSize hook returns per-AmmoId index
  limit within Bedrock1..64. twx_ldp1/twx_nl1 declare25565: explicit64 fallback
  plus warning, not support for arbitrary Java stack sizes. Native drag/merge
  paths and over-limit legacy stacks still need in-game checks.
- Client common `InventoryItemRenderer::$render` hook replaces pass0 icon using
  gun/ammo display `slot` PNG via the existing guarded UI texture cache. Full
  reference/int signature assertions; no by-value empty UIItemRenderInfo,
  RenderMetadata or function_ref hooks/shared atlas mutation. Targets hotbar,
  inventory/container slots using this renderer; per-screen rendered logs added.
  **No screen has been newly game-tested by the agent**; other UI/atlas/drag/glint
  paths may retain fallback icons. Failure/menu/outside session calls native origin.
- Load pack lang JSON (including tr-TR locale filenames), current language per-key
  →en_us→key fallback. New items store native display.Name in English so names
  survive client-hook failure. Client getHoverName hook resolves current locale
  without rewriting inventory NBT; keep real player/anvil names. Only the client
  SDK exports this name method; server writes the English fallback.
- **Not yet:** third-person/dropped real gun/item appearance (category placeholder
  expected), attachment mechanics, ammo box, per-gun creative entries, special
  UI coverage and >64 ammo stacks. Milestone1 single-player item code is landed,
  but native item/icon/name/survival/RTX acceptance is still pending, not declared done.

### Validation / scope

- Production installed325/325 gun models and reference54/54 default audited;
  all source positions roundtrip `(p-origin)+origin` exactly (max0), selected
  Timeless/block_17/AK47/cz75/glock_17 UV regression0 failures. Installed325/325
  gun and80/80 ammo slot assets exist. Offline regression script passes.
- 168 tests /203,996 assertions passed,0 failures/skips. Pure tests cover item
  NBT schema/initial state, stack caps, language fallback, slot mapping, BP behavior
  constraints, half preservation/depth examples and prior UV/animation regressions.
  No installed gunpack changed or game process started/terminated.
- Windows x64 release client/server builds and BP/RP JSON/PNG validation passed;
  `git diff --check` passed. Game closed; client0.3.23 deployed. Final DLL/PDB/
  manifest hashes match; manifest platform/version and exact RP/BP paths+hashes
  checked (11/5 files). No new in-game acceptance claimed.
  Client DLL SHA256: `4ae1147c53104f8c621968961b376038f12fd7d4a1eb2a82fcd0e05875219650`;
  server: `fd9c6bdecf8af279ad8283f32a066f42024fb447a3c72380ede5f27dea79dbf2`.
- Detailed limits, actual-log findings and tests: `docs/HK-DEPTH-0.3.23.md`,
  `docs/ITEMS-0.3.23.md`. BDS testing/data sync/server-only warning remain **last**.

## [0.3.22] - 2026-10-26

### User-tested 0.3.21

- HUD now closely matches Java; fresh closed-bolt AK47 was always correctly031,
  empty/low ammo red works; RTX toggle/menu/world-switch stability passed.
- Timeless/HK416D unchanged by depth1/2 or sampler0/1. Timeless looks like much
  of the gun texture compressed into its decal. Do not keep treating alpha/mips
  or a missing chamber as established causes.

### Fixed / proved

- Trace float32 Vertex UV → Tessellator mNextUV0/vertex → MeshData UV vector →
  default native layout field4/type4 → Mesh raw buffer. Version-pinned binary
  evidence proves **2×16-bit normalized UV**: multiply65535, ceilf, store low16,
  **no clamp**. This is not float32/half UV; default UV branch selection is proved,
  not inferred from finding an unused packer. Read-only reproducible script added.
- Timeless V `.7890625→1.005859375` packs to words `51712→383`, decoded
  `.78907454→.00584421`, interpolating backwards across most of the texture.
  This explains the user's observation without assuming material shader frac.
- Add tested gun-upload compatibility transform: split in original linear UV
  coordinates at integer repeat boundaries, then integer-rebase each piece into
  [0,1]. Timeless becomes two quads at36/37 of its original V span. Preserve
  reversal, negative/zero/multi-tile UVs, positions at original corners, normals,
  winding, original face order; use post-split native draw counts for both variants.
  In-range faces copied unchanged. Java source-model UVs and rigid groups remain
  immutable; default mesh-once/bone path, RTX selection, arms and cache safety retained.
- No unsafe float-layout/sampler fabrication or shared native state edits. Java
  default gun textures repeat, not clamp (no installed PNG mcmeta found). Native
  normal16-bit quantization remains; actual GPU sampler is not claimed captured.
- Extend production pack audit + `audit-gunpacks.py --uv-only`: installed325/325
  guns/1,180,714 source faces plus independent reference54/54 default guns.
  ClassicRCCRP4 guns/28 outside faces, default2/1223, other3 packs0; all1265
  resulting installed pieces pass production split/pack/interpolation checks.
  Worst examples: kar98 locator V3, block_17 V1.0126953125, Timeless V1.005859375;
  cz75/glock_17 have many zero-UV-area faces. Counts include hidden/locator faces,
  not1265 proven visible defects or325 in-game tests. Separate per-pack reports added.
- Offline images now show Java / broken packed endpoints / fixed split controls.
  Timeless fixed nearest crop matches Java0/7672 differing pixels (all3 HK crops
  likewise match); third-party images stay outside repository/gunpacks.

### HK416D evidence / unresolved

- Refute the proposed helper-fold divergence for the actual3 white-text faces:
  both decal `bone` and body `gun_body2` retain named bone boundaries; labels
  have no cube helper. Production prepack clip z/w:3072 comparisons against
  same-source Java-style path,0 bit mismatches. Keep Java DFS draw order.
- Java entityCutout inherits **LEQUAL**; however these authored decals have
  inflate, so they are not strictly coplanar with the body. Do not claim arbitrary
  coplanar polygons or differing named-bone chains guarantee bit-identical GPU depth.
- Stronger next candidate: native **position half** encoding can erase the
  0.001pixel outward separation on cube0/2 (localX~-.34 becomes a plane exactly
  coincident with the body). Numeric production audit + regression fixture added.
  Actual position branch is backend-capability-dependent and **not read back in
  this run**; no speculative geometry/transform rewrite. **HK white-text flicker
  remains unresolved**, and its UVs do not overflow.
- Opt-in mesh diagnostics log bounded read-only native layout/raw metadata,
  position slot size and packed UV words where CPU bytes remain available.
  No forced re-encoding/GPU readback; empty raw bytes are reported honestly.

### Validation / scope

- Windows x64 release client/server builds passed;162 tests /81,789 assertions
  passed,0 failed/skipped. Installed and reference UV audits have0 failures;
  no new in-game/GPU/RTX acceptance claimed. Existing LL hook macro warnings remain.
- Game closed; client0.3.22 deployed without starting/terminating the game.
  DLL/PDB/manifest SHA256 match final build; manifest version/platform and exact
  RP/BP file sets + hashes verified (4/2 files). `git diff --check` passed.
  Client DLL SHA256: `83083cda06e6f0b876565131fcb5addd5dd4335fa50781954d74394bc4ff944a`;
  server: `9e4d6b0f35dd17b3cc66d01f729ce234a2d85455f5c2eb69d9ef5b5f2180737c`.
- Version0.3.22; details/reproduction/risks: `docs/UV-PACKING-0.3.22.md`,
  `docs/UV-AUDIT-INSTALLED-0.3.22.md`, `docs/UV-AUDIT-DEFAULT-0.3.22.md`.
  ROADMAP retains BDS testing/data sync/server-only warning **last**.

## [0.3.21] - 2026-10-26

### User-tested 0.3.20

- `7fce9c2` crosshair and body/head/kill markers + corresponding sounds passed.
  Mixed numeric/percent ammo is correct display-driven TACZ behavior, not a HUD bug.
  Current production audit confirms 18 percent displays/guns (13 twx, 2 cyber_armorer,
  1 ccrp, 2 sfms); the planner's “14 twx” subtotal was off by one. No style override added.
- User found HUD font/proportions/version line unlike Java. Timeless_50 pattern and HK416D
  white text remain wrong; blend0/1 had no visible effect. Alpha threshold did not fix them.
- User decision: BDS testing, gun-pack data sync and server-only warning go **last**;
  ROADMAP updated. This release builds both variants but does not start BDS integration work.

### Changed / investigated

- Extract tested TACZ GUI layout math, matching current/reserve/version positions and
  independent1.5/.8/.5 font scales, 1×18 separator, 39×13 gun HUD and 10×10 fire-mode icon;
  preserve Java integer truncation for fire-mode/version placement. Bedrock scaled UI units
  map1:1 to Java GUI units, without multiplying physical GUI scale a second time.
- Use the game's retained original/default bitmap font rather than the alias's modern UI
  override; normalize digit advance to6 and use the same font metrics for measurement/draw.
  Restore grey shadowed version line: native SharedConstants Major.Minor.Patch + mod version,
  e.g. `1.26.51-0.3.21`, without launcher/build-revision suffix. No copied/custom font texture.
- Keep correct strict low-ammo/percent/bolt rules; add inventory/dummy color tests and
  read-only DummyAmmo HUD support. No heat simulation/bar, ammo-box or attachment-capacity
  gameplay added. Preserve50ms cache and creative9999, infinite∞, hud_empty/red fallback.
- 030/031: no dropped chamber found in the HUD formula. Production AK47 has closed bolt,
  initial magazine30/rawChamber=true; initialAmmo→HUD tests confirm031 (open bolt030).
  The screenshot lacks frame-specific raw NBT, so do not invent a chamber or claim its state.
  `/tacz rdebug hud` logs magazine/raw chamber/bolt/final text and font/GUI metrics for diagnosis.
- Exact installed decal UV audit: Java/native divide by **geometry description**, with zero
  inset; negative size retains reversal and JSON up/down have the same face routing.
  Timeless normalized `(0,.7890625)→(.533203125,1.005859375)`, PNG texels
  `(0,202)→(136.5,257.5)`, identical both sides. HK white text localized to bone/cubes0,2,3;
  all four-corner UVs match production-model tests. Detailed rectangles in the evidence doc.
- Add read-only `scripts/analyze-decal-sampling.py`: raw crops, Java/native UV point-repeat
  controls, clamp/linear/mip hypotheses and contact sheet. Controls match pixel-for-pixel;
  simulated filtering blurs tiny text, **not proof of the actual native sampler**.
  Third-party output images stay in approved temporary storage, not the repository/gunpacks.
- `/tacz rdebug sampler 0|1`: default0 retains established ImageBuffer upload; experimental1
  uploads a typed single-level TextureContainer, explicitly one mip/no mip dropping.
  Log requested/native metadata mip counts and texture/UV dimensions; rebuild only at resource
  boundaries, keeping immutable group meshes, bone animation, arm handling and native RTX path.

### Evidence / limits

- Java entity texture state disables blur/mips. Native actual point/linear/wrap/clamp and
  automatic mip behavior remain **unverified**: installed SDK SamplerStateDescription is an
  empty placeholder, not safe to mutate/index as a real sampler array. No unsafe shared-state
  edit, speculative UV rewrite or geometry/depth workaround. Sampler1 is not a point-filter switch.
- **Decal root cause/fix is not established.** This release excludes the UV-rectangle mismatch
  and supplies a bounded mip A/B, not a claim that Timeless/HK416D are fixed or RTX-tested.
  Exact HUD pixel appearance, bitmap fallback and the experimental upload still need in-game
  screenshot/RTX/world-switch acceptance. Prior gameplay/skin/kill-count gaps remain.
- Evidence, all rectangles, sampling-image legend and regression steps:
  `docs/HUD-SAMPLING-0.3.21.md`. No installed gunpack changed or encrypted content accessed.

### Validation / deployment

- Client/server Windows x64 release builds passed; **158 tests / 78,054 assertions** passed,
  zero failures/skips. Production offline audit325/325 loaded; four decal UV controls agree.
  `git diff --check` passed.
- Game closed; client0.3.21 deployed. DLL/PDB/manifest SHA-256 values match final build,
  manifest platform/version checked; RP/BP exact path sets + hashes match (4/2 files).
  No game process terminated; no new in-game run by the agent.
- Client DLL SHA-256: `186c19a634fa1eb40d8fba3877049bdf47dc3c87991c775fc84ffbeab6c69588`.
  Server DLL: `bbfffbec058d876f7f8d8f848345898230879968d063d91bf53e9aa0afc58df2`.

## [0.3.20] - 2026-10-26

### User-tested 0.3.19 / continuation review

- `91e4d2b` was subsequently deployed. User passed m4a1/glock_17/deagle reload magazines,
  glock/deagle put-away, b93r's removed face-level bullet, open-bolt single-number ammo,
  and ccrp:sr_3m / sfms:mgl416 / cyber_armorer:g58_dian / classicr:ak12 / twx:twx_b3.
  **No acceptance report yet** for HK416D decal, P320 inspect, `/tacz guns`, `/tacz packs`.
- Reviewed and retained the interrupted task's uncommitted alpha/HUD/crosshair/hit-feedback
  implementation. Fixed text-mode PNG embedding (all 26 images were transcoded), completed
  HUD pipeline-owner invalidation/client identity/disable guards, and matched Java's float
  percent rounding (`1/40 -> 003%`). Added byte-for-byte embedded-image regressions.

### Added / changed

- Respect Java's actual display transparency switch: `GunItemRendererWrapper.java:217–220`
  uses `entityTranslucent` only for `enable_transparency=true`, otherwise `entityCutout`.
  The installed Timeless_50 **and** HK416D omit that flag. Do not automatically blend their
  decals or claim the planner's proposed shared root cause was established.
- Transparent displays select the native moving-block blend layer, with fully opaque groups
  before other groups and stable DFS order within each phase; keep immutable rigid meshes,
  per-bone matrices, full-bright behavior and independent arm materials. Cache a cutout-mask
  texture (`alpha <26 ->0`, otherwise255, RGB unchanged) to approximate Java's .1 discard
  on the existing native alpha-test route. `/tacz rdebug blend 0|1` selects legacy/raw versus
  display-routing/cutout compatibility (default1); explicit material7 is a separate blend experiment.
- Read-only PNG/UV audit confirms Timeless pattern's tiny west face and 128 UV / 256 PNG:
  alpha0=3,899, alpha255=2,187, fractional=1,586; only10 texels at104–106. Its UV V exceeds1.
  HK416D: 4,224 per-face entries, **zero fractional-alpha footprints**. Keep ignoring
  uv_rotation (Timeless20/1,358): reference FaceItem/BedrockCubePerFace ignore it too.
- TACZ-style bottom-right ammo/reserve HUD, strict low-ammo red rule, normal/percent style,
  effective closed/manual chamber sum versus open-bolt no+1, creative9999, infinite∞,
  pack hud/hud_empty icons and embedded fire-mode icons. Inventory-fed display hides reserve;
  this does not implement inventory-fed shooting. No unimplemented heat bar.
- Replace vanilla crosshair with TACZ textures, default dot_1, client `config/hud.json`
  `crosshair_type`. ADS>.9 hides unless display forces; reload/animation-hide still win.
  Gate old yellow probe UI behind `/tacz rdebug probe 0|1` (default0).
- Server accepted-damage hit/kill packet to shooter, retaining launch GunId and server headshot
  result. Client-thread flesh_hit/head_hit/kill sounds from display; kill replaces hurt sound.
  Four-quadrant hit marker fades300ms; recent headshots red; only kills expand gap4→8.
- World/menu/client gates, bounded marker queue, cross-world sound-task cancellation and
  explicit texture release to original owners; HUD also invalidates on buffer/frame-builder/
  lighting changes. Native UI and cursor signatures checked at compile time.

### Limits / decisions

- **No new in-game acceptance run.** Native blend depth/write/sorting equivalence and RTX
  transparency are not established. Reuse the current pipeline's native layer, log selected
  alpha/depth/blend descriptors, warn on unavailable blend and explicitly fall back to cutout.
  No shared native-state mutation, speculative RTX material or geometry depth offset.
- Cutout masking before filtering only approximates Java's sampled-alpha discard; wrap/clamp,
  native cutoff and filtering remain risks. Timeless/HK416D fixes are **not claimed**.
  Stable group ordering is not per-triangle translucent sorting; legacy path0 stays diagnostic.
- Kill-count overlay: **Not yet**. Dummy ammo/ammo boxes/attachment capacity, Java version
  small print and ShoulderSurfing/refit UI are not implemented; missing HUD PNG skips rather
  than drawing a checkerboard. Prior B93R authored reload/P320 inspect/skin/gameplay gaps remain.
- Evidence, implementation divergences, user choices and regression steps:
  `docs/HUD-ALPHA-0.3.20.md`; current queue: `docs/ROADMAP.md`. No gunpack files changed/decrypted.

### Validation / deployment

- Client and server Windows x64 release builds passed. **153 tests / 77,964 assertions**
  passed, zero failures/skips (10 added cases). `git diff --check` passed.
- Game closed; deployed client0.3.20 DLL/PDB/manifest and both packs. Manifest version/platform
  checked; all three artifact SHA-256 values match; RP/BP exact path sets and hashes match
  source (4/2 files). No game process terminated; gunpacks outside deployment targets.
- Client DLL SHA-256: `a34dc01e22ade4e66b9f5506b01876875901368c58358deb8ee39683d06a3018`.
  Server DLL: `fc57901fae170d76c1eac20fa734d31a6f0b890d2819fa83691e7c4d05ce56b7`.

## [0.3.19] - 2026-10-26

### User-tested 0.3.18 / real in-game cost

- User confirmed `5aac463`: mesh-once rendering almost perfectly eliminated motion
  jitter/flicker, and internal gun animation now works under RTX; no new-path problems noticed.
- Real `[gun-perf]` N=120 CPU totals (not GPU): `2026-10-26.2.log:276/289`, raster old
  path 0 **4.116 mean / 5.038 max ms** versus path 1 **.141 / .486 ms**, 1 versus 29 gun
  submissions (both +4 arm draws). RTX path 1 `.2.log:427`: .158/.284 ms, 29+4 draws.
  Latest `.7.log:180`: RTX path 1 **.117/.363 ms**, 21+4 draws; no path 0 in that run.
  Different guns/runs are not a matched A/B. Source/scope details: `docs/MULTIGUN-0.3.19.md`.

### Fixed / changed

- Implement TACZ's functional `additional_magazine` rendering: instance the real magazine
  subtree at the keyed extra-magazine matrix, excluding its original root transform/parent
  chain (which can be zero-scaled). Keep immutable groups/shared arm frame; path 0 also
  implements this functional reference. User-reported reload cases covered with real assets:
  m4a1, glock_17, hk_mp5a5, deagle_golden, cz75, deagle, fn_fal, g36k, hk_mk23, m9a4.
- Open-bolt HUD/probe/command text no longer misreads raw HasBulletInBarrel as +1.
  Preserve TACZ creative-builder NBT (raw true even for open bolt); existing consume checks
  already ignore it. m249/aa12/minigun must show zero usable rounds when the magazine is empty.
- Glock/Deagle put-away: their shipped scripts look up undefined SWITCH_MODE_TRACK;
  sol2 previously threw on nil and forced static_idle (confirmed in user log). A missing
  optional track lookup now returns -1/no-op, allowing the original put_away clip/seek/HOLD.
- Remove the visible placeholder yellow bullet cubes, keeping the behavior entity/physics/
  hit logic. Like TACZ, normal ammo without an entity model should be invisible. Dedicated
  ammo entity models and tracers remain future work, not a generic particle substitute.
- Gson-compatible lenient JSON syntax and typed primitive coercion: array trailing commas
  become null entries; leading + numbers are tree strings coerced by numeric fields;
  string booleans follow TypeAdapters. Unquoted/single-quoted literals supported; object
  trailing commas and invalid typed values remain errors. Verified with actual Gson 2.10.1,
  including JsonElement→POJO versus streaming differences; `scripts/GsonProbe.java` retained.
- `/tacz guns [namespace]` lists sorted IDs in readable chunks to chat and log. `/tacz packs`
  also reports each pack's namespaces/gun count/missing-asset gun count. Startup aggregates
  each gun's missing model/texture/animation/script/sound resources into one `[gun-assets]` line.
- Read-only production-loader audit of installed packs: **325 indexes / 325 guns loaded**,
  80 ammo / 36 logic scripts. Previous 322 was the successful-load count, with three data
  failures; nine display failures overlapped some affected guns. All core display assets
  now parse/exist in this snapshot; missing optional sounds are separately listed.
  `classicr:tec_9` still warns about two unsupported animation values (`-` / Molang path).
  Re-runnable per-gun table/unknown fields/APIs: `docs/GUNS-0.3.19.md`; queue: `docs/ROADMAP.md`.

### Not yet / decisions

- B93R is a distinct reload case: original clips do not key additional_magazine; the normal
  magazine follows mag_and_lefthand offscreen. Needs Java frame comparison, not invented keys.
- HK416D static white-text z-fighting and P320 inspect tilt investigated but not safely fixed:
  illuminated in Java changes light only, not polygon offset; thin source faces and authored
  inspect/camera rotations are not sufficient evidence to nudge geometry or change matrices.
- Confirmed causes: minigun's default 30 = unimplemented inventory feed; AWP needs manual bolt;
  AUG needs builtin scope attachments. Heat/charging/explosion/melee/extensions are not newly
  implemented. HUD/crosshair/hit feedback, items, effects, skin and View Bobbing aim sway remain.
- Third-party loadability does not imply Arcana/gameplay compatibility. Unknown fields/APIs
  are listed, not silently simulated. Removed encrypted Vanguard pack is not accessed/decrypted.
- Decisions for the user and evidence: `docs/MULTIGUN-0.3.19.md`.

### Validation

- Both client/server Windows x64 release builds passed; **143 tests / 77,719 assertions**
  passed, zero failures/skips. Production offline audit: 325/325 data/display/geometry loaded.
  **Deployment pending: the user is playing; no deploy script run, no game process stopped,
  no loaded mod/resources overwritten.** Close the game before deploying DLL and RP/BP together.

## [0.3.18] - 2026-10-26

### User-tested 0.3.17 baseline

- Camera-bone animation correctly follows the game Camera Shake option, including live
  changes. Sprint while aiming and recovery on release passed in all user-tested cases.
- Preserve these fixes. Earlier moving-face jitter/flicker stops entirely under freeze;
  matrix-driven arms animate under RTX while the rebuilt gun does not. These are user tests.

### Changed

- Default first-person render path is now immutable bone-local meshes plus per-draw bone
  matrices. Keep named-bone animation/visibility boundaries; fold only static anonymous
  cube helpers into ordered rigid draw runs, preserving DFS quad/UV/winding order. AK47:
  605 parsed bones / 549 face-owning bones -> **43 groups, 29 default-visible gun draws**.
  No pose-baked vertices/upload on path 1; winding debug variants are cached independently.
- One cached BoneFrame drives gun parts and both arm attachments, outside the unchanged
  ADS/constraint/camera/model-FOV/put-away transform. Publish actual retained-item visibility
  state; skip existing groups for chamber/ammo/mag/sight/handguard/functional rules. Keyed
  additional-magazine visibility now reaches both paths; attachment gameplay stays deferred.
- `/tacz rdebug path 0|1` selects retained animated bake (0) versus new default (1) in an
  integrated client. Empty-name pose channels safely use path 0 with a warning. Keep old
  bake/upload benchmark; add per-second path/draw/cache/CPU diagnostics, one-time upload cost
  and 120-frame steady mean/max/prepare/draw measurements for in-game A/B comparison.
- Resource-scoped cache is keyed by display+model+texture; stable per-group native mesh
  addresses, unique runtime texture names and existing RenderResourceKey release/owner checks
  prevent per-pose reconstruction and preserve the world/pipeline/pink-texture lifecycle.
  No new native hook or opaque by-value ABI path.
- Equivalence: 35 AK47 clips plus static-idle blends, 2,310 poses / 16,574,320 vertices,
  max position error 4.76837e-7 blocks (<2e-6); nonsingular normal error 2.38419e-7; exact
  UV/order and both arm matrices. All singular/zero-scale positions remain checked; only
  undefined singular-normal comparisons excluded. Details: `docs/RENDER-0.3.18.md`.

### Evidence / Not yet

- User-run 0.3.17 native rebuild baseline: 3.788 ms mean raster / 3.862 ms RTX (120 poses).
  Latest offline pure bake .0525 ms vs new matrices .0139 ms, excluding native upload/draw/GPU.
  **New in-game CPU cost, jitter disappearance and RTX internal animation remain acceptance
  items**, not results inferred from tests. New path removes the suspected repeated upload
  mechanism and follows the user-validated arm matrix principle; GPU packing stays unknown.
- Not yet: HUD, shells/muzzle flash, real skin/Persona/native-arm experiment, attachments,
  and View Bobbing aimed-walk left/right sway. No source-geometry or depth/material workaround.

### Validation

- Client and server x64 release builds passed; all **138 tests / 73,430 assertions** passed
  (zero failures/skips). Client 0.3.18 deployed; DLL/PDB/manifest SHA-256 matched final
  artifacts, and resource/behavior packs matched exact source file maps and hashes (4/2 files).
  No new in-game acceptance run. Final client DLL SHA-256 is recorded in `docs/RENDER-0.3.18.md`.

## [0.3.17] - 2026-10-26

### User-tested 0.3.16 baseline

- Camera-bone firing shake now works. Held sprint resumes after ADS, but sprint attempts/
  flicker while ADS is held regressed. This is user testing, not an agent-run game test.
- All reported mesh jitter/flicker occurs while moving and stops under freeze, including
  the last two regions. The earlier static-z-fighting attribution is not established.
- User selected route 1 (own renderer, static model-space meshes + bone draw matrices),
  moved to **0.3.18**, plus a separate later small native-arm/real-skin experiment.

### Fixed / Changed

- Gunpack camera animation now follows the live game **Camera Shake** switch, not View
  Bobbing. Installed SDK OptionID has no named constants; current 1.26.51.01 video and
  accessibility bindings both use ID **570 / 0x23A** (read-only binary audit). Use native
  `IOptionRegistry::getIfValid` and `Option::save(vector&)` in memory; require save tag
  `camera_shake`, fail closed if unavailable. No BoolOption cast, opaque iterator, file
  polling or restart needed. Remove/migrate `camera_bone_animation` from aim.json.
- Sprint intent and consumption are now separate end-to-end: retain raw/processed native
  latches, suppress state processing plus independent RawMoveInput extraction, filter
  SprintDown/Sprinting/StartSprinting at the owned sender/subclient's mutable packet egress,
  and drop only standalone StartSprinting actions. Preserve StopSprinting/unrelated bits.
  Server rejects native sprint=true while aim/non-finishing reload policy is active instead
  of relying only on its later tick correction. Native toggle callback is confirmed to XOR
  raw SprintDown; no custom toggle/W timer or forced setSprinting(true) is introduced.
  Tests cover repeated blocked ticks, held release/resume, toggle cancellation, double-tap
  request suppression/no queued key, vanilla ineligibility and the old boundary regressions.
- Record upload-position quantization (possibly half/packed positions) as the **working
  hypothesis**, not a verified GPU format or implemented fix. SDK MeshData is float32 vec3;
  VertexLayout and VertexField/VertexFieldType are opaque/empty. No renderer rework here;
  GunRenderer's only change is the requested camera-option gate.
- Detailed current findings and test plan: `docs/CAMERA-RENDER-0.3.16.md` (0.3.17 addendum).

### Not yet / Known issues

- With View Bobbing ON, aimed walking sways the gun left/right. Recorded, **not fixed**.
- Moving gun mesh jitter remains; upload encoding needs capture/native-layout evidence.
  Route 1 rework is 0.3.18; native arm rendering/Persona feasibility is a separate experiment.

### Validation

- Server/client x64 release builds passed; **135 tests / 50,123 assertions** passed with
  no failures/skips. `git diff --check` passed. Known LL hook-macro unused-variable warnings
  remain. Deployed `0.3.17 / client`; SHA-256 for DLL/PDB/manifest and exact relative-path/
  hashes for all 4 resource-pack / 2 behavior-pack files match output/source.
- No agent-run new in-game option/sprint acceptance test; native hook paths must be tested.

## [0.3.16] - 2026-10-26

### User-tested 0.3.15 baseline

- Passed: recoil direction, ADS placement, aimed sway and aimed reload.
- Failed: camera roll/shake absent; held sprint does not resume after aim release.
- Freeze reduces flickering to two regions; depth 1/2 appeared unchanged without clipping.
  User also reports frequent small per-face gun-mesh shifts. These are user observations,
  not a new agent-run game test or proof of a GPU cause.

### Fixed / Added

- Camera: current Bob View is disabled, and 0.3.15 explicitly gated both consumers on it.
  Existing log contains only hook installation, no consumed flags. Add independent
  `aim.json` `camera_bone_animation=true`, leaving game settings untouched. Study GPL-3.0
  Do-A-Barrel-Roll-Bedrock's client-native render-camera-component timing; inject orientation
  before typed setupCamera, restore at callback-scoped prep/render exit with same-world,
  registry/entity and subsequent-writer checks. No persistent pending owner, player-look
  mutation, packets/Molang or unsafe matrix fallback. Exact signatures/entt hashes checked;
  use existing const ECS storage to avoid native component construction. Add entry/rejection/
  injection/restoration, peak-roll and native view-orientation diagnostics (not GPU proof).
- Sprint: mask raw/processed held latches only while native input state is processed, then
  restore via RAII, including exceptions. Retain sprint-state suppression during ADS/reload;
  afterward vanilla sees held input and decides eligibility. Never force sprint true.
- Opt-in `/tacz rdebug mesh <0|1>`: consecutive CPU position hashes/max deltas, same-pose
  repeat bake, Tessellator position comparison, documented native raw-data size/hash and
  actual draw clip-matrix stability/translation diagnostics. No opaque packing inference.
  Log selected versus captured depth mode to expose frozen-transform depth comparisons.
- Real AK47: 7,608 vertices, maximum absolute coordinate 1.5364 blocks, fixed pose repeated
  240 times with identical hash and zero delta; authored shoot adjacent max .0484827 blocks,
  quad-edge delta 3.57628e-7 blocks. Bake already uses small model space, not world space.
  **Live jitter root cause, downstream packing and the exact two visible cubes remain
  unconfirmed**; no speculative mesh/geometry fix or render rework is included.
- Attachable/runtime pack/Lua/functional bone/retained gun/real-skin/Persona/RTX comparison,
  Java draw-order/depth limits, decisions and regression/evidence plan:
  `docs/CAMERA-RENDER-0.3.16.md`. Recommend own mesh-once/bone-matrix route for 0.3.19;
  native player-arm hybrid is a separate future feasibility task, not an implemented fix.

### Validation

- Server and client x64 release builds passed; **130 tests / 47,989 assertions** passed,
  zero failures/skips. `git diff --check` passed. Only known LL hook-macro unused-variable
  warnings remain. Deployed `0.3.16 / client` to the configured LeviLauncher version;
  DLL/PDB/manifest SHA-256 and all 4 resource-pack / 2 behavior-pack files match output/source.
- No agent-run in-game camera/sprint/jitter/Persona/RTX acceptance test. Do not equate
  build/unit-test success with visible rendering or measured GPU behavior.

## [0.3.15] - 2026-10-25

### User-tested baseline

- 0.3.13/0.3.14: right-click interception, hold/release ADS, smooth iron-sight placement,
  world FOV zoom, lower aiming sensitivity, shooting animation, pitch clamp, switch/focus aim
  reset and world switching passed. User confirmed RTX honors whole-gun ADS placement while
  baked internal gun animation remains static (`docs/RTX-0.3.10.md`). Not an agent-run test.

### Fixed / Added

- Inverted recoil: runtime traces prove native turn negates pitch but preserves yaw, with
  next-frame camera-to-actor copy. Map TACZ actor-angle deltas to `(-pitch,yaw)` native input;
  preserve Java's yaw left/right convention. Remove misleading immediate-no-change warning;
  add per-axis tests and one diagnostic summary per settled/cancelled burst, separating
  intended/submitted/observed angle totals. Native clamps and ADS MDV bypass remain intact.
- Model-only ADS FOV: 45 was already parsed correctly for AK47, but late Camera projection
  stack edits had no established RenderDragon consumption. Use `inverse(Pnative)*Pmodel`
  in the shared draw transform instead, mathematically the same clip-space projection,
  increasing model size at 70 ->45 without changing world zoom. Keep Java's existing inverse
  sight transform; add origin clip-coordinate and optical-axis NDC diagnostics, no guessed
  hand offset. Native per-pass projection and lighting/RTX equivalence still need validation.
- `constraint`: reference translation *16, positive-degree rotation coefficients, component
  max blending and model-dependent transition recovery. Ancestor translation/rotation path
  excludes the constraint's own coefficient channels/scales; apply weighted Rx/Ry/Rz and
  direction-basis translation compensation AFTER ADS on the common gun/arm matrix.
- `camera`: quaternion (x,y,-z), log-space blend and uncapped sqrt(zoom) ADS multiplier.
  Apply visual-only pitch/yaw/roll before native Camera view-dependency calculation scoped to
  typed setupCamera; native inverse-view/axes/frustum follow. Apply matching hand quaternion;
  Bob View gates both. No player rotation/turn/input packet or persistent camera-ECS write.
  Signature checks and runtime consumer/retained-view diagnostics do not claim a GPU result.
- Aimed reload follows Java: keep aim/FOV and the ordinary tactical/empty/xmag clip; no separate
  aim-reload variant exists in AK47. The new ADS constraint compensates the hip-pose movement.
- Sprint re-entry: clear local sprint input/flags before/after native client input processing
  and block native setSprinting(true) for that exact live owner during aim/non-finishing reload.
  This fixes the request source rather than repeatedly clearing sprint only after each frame.
- Migrate aim.json preserving unrelated keys: `screen_distance_coefficient=1.33` and
  `zoom_sensitivity_base_multiplier=1.0` (clamped 0–2) in the requested MDV formula.
- Safely skip only vanilla HudCursorRenderer while ADS progress>.9 (unless show_crosshair),
  state-machine hideCrossHair or reload; custom HUD/crosshair/hit marker remains deferred.
- Z-fighting investigation: independent TACZ-formula tests for 25 suspect cover/chamber cubes
  agree on vertices/face/UV order, including rotated helper pivots and inflate. Read-only
  `scripts/analyze-ak47-geometry.py` finds source coplanar/near-coplanar overlapping faces;
  cover2 slope gaps can be ~7.54e-8 blocks. Do not edit source cubes speculatively.
- Integrated-world `/tacz rdebug freeze <0|1>` freezes the published pose/common transform;
  `/tacz rdebug depth <0|1|2>` compares native vs model-only .05/16 and .10/16 depth mappings.
  Default 0, no shared depth clear/material mutation. Log native projection/near/far and
  material descriptor depth func/write/bias for runtime comparison; GPU state remains unknown.

### Validation

- Server and client release builds passed; **126 tests / 46,949 assertions** passed with no
  skips, `git diff --check` passed. Deployed `0.3.15 / client`; DLL/PDB/manifest hashes and
  all 4 resource-pack / 2 behavior-pack files match the final output/source.
- Final build/test/deploy records, source evidence, decisions and eight-part regression plan:
  `docs/ADS-CAMERA-0.3.15.md`. No 0.3.15 game launch/acceptance result claimed.

### Not yet

- Z-fighting's exact GPU/material/depth cause or a cause-level cure. Source overlaps are proven,
  but Java stability vs Bedrock flicker is not explained conclusively. Dedicated render-pass,
  GPU capture and mesh-once/bone-matrix work are deferred to planned **0.3.19**.
- RTX baked internal animation, pixel-copy skin fix, custom HUD/hit marker, attachments/crawl,
  scopes and verified touch/controller/VR/custom camera support. Camera hook consumption,
  Lamium detached camera coexistence and model projection semantics need in-game acceptance.

## [0.3.14] - 2026-10-25

### Added

- Camera recoil following TACZ GunRecoil + CameraSetupEvent: natural cubic splines (Commons
  Math 3 SplineInterpolator's zero endpoint second derivatives), sorted keyframes, per-shot
  uniform range samples, initial (0,0), and time*1000+30 ms knots. This is neither Catmull-Rom
  nor a 30 ms dead zone. Preserve natural spline overshoot rather than clamp curve values.
- Each client-accepted shot, including scheduled burst rounds, replaces the current pitch/yaw
  curves and resets their previous samples to zero. Per frame apply negative curve-value
  differences to the actual local look through `LocalPlayer::_applyTurnDelta(Vec2 const&)`,
  after MinecraftGame::update. Already-applied rotation stays; older recovery tails are not
  summed. No added spring, automatic centering, server-forced kick or fabricated input packet.
- Snapshot ADS progress and iron_zoom per shot for `1-aim+aim/min(sqrt(zoom),1.5)`; crawl and
  attachment multipliers remain neutral 1 until those systems exist. A scoped player-specific
  thread-local marker bypasses only 0.3.13's MDV mouse sensitivity during programmatic turns;
  normal mouse motion keeps MDV scaling. Native turn/focus signatures are compile-time checked
  against the installed 26.51.1 client headers; no opaque-by-value detour.
- Guard against missing/stale world/client/player/gun, UI, death/spectator, put-away, focus loss
  and leave/disable; discard pending curves without undoing real rotation or replaying a stale
  tail. Malformed axes warn once and are disabled independently instead of throwing into the
  native frame; absent axes are normal. Bounded shot/look and server-angle traces support the
  morning check of actual view rotation, client-input propagation and any snap-back.

### Validation

- 113 tests / 44,106 assertions pass. Includes an independent AK47 Commons Math formula table,
  seeded randomization bounds/reproducibility, +30 ms/sorting, natural cubic/domain behavior,
  modifiers, timestep deltas, invalid axes, replacement overlap and no synthetic recovery.
- Final builds/deployment verification: `docs/RECOIL-0.3.14.md`. No in-game run by the agent;
  actual rotation magnitude, native clamp/turn behavior and server persistence remain runtime
  acceptance items, not facts established by compiling or reading PlayerAuthInput's fields.

### Not yet

- Attachment RecoilModifier evaluation, crawling pose detection, scopes, third-person recoil,
  touch/controller and detached-camera compatibility. The ordinary native turn path is used;
  another mod's zoom/freecam may modify or redirect it and needs compatibility testing.
- Intentional Java behavior: out-of-domain frames do not force a terminal sample; a stall
  skipping the endpoint may leave a small unapplied return. New shots discard old tails,
  so sustained fire can leave accumulated climb. No non-TACZ recovery workaround was added.
- Camera/constraint bones, HUD/crosshair/hit marker, pixel-copy skin fix and once-built gun
  rendering remain later tasks. Skin fallback and RTX static internal geometry are unchanged.

## [0.3.13] - 2026-10-25

### Added

- Desktop right-button ADS, default hold-to-aim as Java TACZ. Both mouse edges consume
  vanilla use/place while holding a gun; a consumed release stays consumed after a switch.
  `mods/tacz/config/aim.json` supports `hold_to_aim: false` for toggle (restart to apply).
  Hold pre-input resumes after switching; selection/put-away, death/spectator, UI/focus loss
  and world exit reset/cancel as appropriate. Reload is not an ADS prohibition; aim cancels
  sprint locally and on the server. Drawing itself does not block aim, matching LocalPlayerAim.
- Client/server tick-time aiming progress with `aim_time` (base `ads` cache value), +1 ms per
  real tick, clamp/reversal/zero-duration behavior and interpolated client progress. A state-only
  aim packet resolves the authoritative player's held gun; clients never choose progress,
  duration or accuracy. Full server progress alone enables AIM inaccuracy, including burst
  rounds. Expose real progress to ModernKineticGunScriptAPI's Lua view.
- Wire AnimationContext `isAiming` / `getAimingProgress`, allowing pack state machines to select
  aim_start/aim/aim_end and walk_aiming. Optional aim clips are not fabricated: bundled AK47
  lacks aim_start/aim/aim_end, but has walk_aiming; physical ADS uses idle_view -> iron_view.
- Rigid inverse-view translation/quaternion blend on the shared gun/arm draw matrix. Separate
  TACZ second-order dynamics for view placement, world FOV and hand/model FOV, evaluated without
  background worker threads. World FOV uses `2*atan(tan(base/2)/(1+(iron_zoom-1)*progress))`.
  Gun/arm projection lerps toward `zoom_model_fov`, preserving aspect/depth and restoring stacks
  on exceptions. Missing iron_view explicitly retains idle placement.
- World FOV hook at Lamium's `LevelRendererPlayer::getFov(float,bool) const` point; mouse
  sensitivity uses `_applyTurnDelta(Vec2 const&)` and TACZ default MDV133. Signature assertions
  against the installed 26.51.1 headers, primitive/reference arguments only, no opaque-by-value
  detour. Menu/stale worlds pass through before any client/player/level lookup.
- Server-side transient movement-speed modifier for movement_speed.base/aim/reload (reload
  takes precedence); no base attribute overwrite. Remove on leaving guns/death and hot-disable,
  never serialize it. Use typed native attribute/context/UUID APIs and checked signatures.

### Validation

- 105 tests / 42,822 assertions pass: progress/timing/cache override, FOV/sensitivity,
  deterministic smoother, view blend, projection invariants, full-aim accuracy and speed
  priority; real default/AK47 Lua ADS transitions with optional clip fixtures.
- Release builds/deployment and final artifact checks are recorded in `docs/ADS-0.3.13.md`.
  No in-game ADS test was run by the agent; morning runtime acceptance remains required.

### Not yet

- Scope/attachment ADS modifiers and view selection, crawl/touch/controller, configuration UI,
  weight-speed modifier and third-person synchronized aim animation. Unmodified gun aim_time /
  iron_zoom / zoom_model_fov are used, not guessed attachment behavior.
- Camera recoil (0.3.14), camera/constraint bones (0.3.15), HUD/crosshair/hit marker (0.3.16),
  pixel-copy skin fix (0.3.17) and once-built gun geometry (0.3.18) remain separate tasks.
  Skin still falls back to Steve/Alex. RTX static internal gun animation is still unresolved;
  per-draw ADS matrices are not an RTX geometry-cache fix.
- Bedrock FOV/movement replication, hook composition with Lamium and visual sight alignment
  across graphics modes need game testing. FOV smoothing uses bounded deterministic catch-up,
  clamped view weight and immediate no-world/UI reset rather than Java's unsynchronized workers.

## [0.3.12] - 2026-10-25

### Runtime follow-up and diagnostics — skin still falls back to Steve/Alex

- User tested deployed 0.3.12: arms still show default Steve; no crash reported, no other
  acceptance results supplied. `2026-10-25.4.log` proves the update hook installed at load,
  fired at least 53 times and matched the local skin. All 15 selection records fall back:
  7 expired weak texture snapshots, 8 unverified layouts with an empty native default-mesh
  field. There are zero borrowed-handle binds. This is NOT evidence of a missed enable-time
  event, nor of failed identity matching, nor a malformed 64x64 RGBA image.
- `ClientSkinInfoData::mDefaultMeshName` was wrongly treated as actual skin layout metadata:
  it is empty in every observed selection. A one-time weak texture snapshot also does not
  establish the final vanilla renderer binding. Do not relax layout checks or pin old GPU
  textures as a speculative workaround. Exact update timestamps/unique owners were not logged.
- Added diagnostic-only update events (first 128, total count at disable), snapshot identity
  addresses/shared-owner match kind, update-time texture/handle/loading state, and one actual
  draw-return/source record per selection. World attribution reads only the atomic session
  token, with no main-menu client/level service query. Selection/rendering policy is unchanged.
- No verified draw-time/current-repository skin lookup or neutral native arm-render contract
  was found in the installed SDK. Version stays 0.3.12; diagnostic draft is not deployed and
  no 0.3.13 fix is claimed. Evidence, safe-API audit and next options: `docs/SKIN-0.3.13.md`.

### Changed (observer implementation, not a completed skin fix)

- Replace the first-person arm skin's render-thread serialized-image read with a weak observer
  of native `ClientSkinInfoData::updateSkin`. Correlate its input/stored shared-owner identities
  with `LocalPlayer::mSkin`, then borrow the game's existing typed `mce::ClientTexture` handle.
  No custom-skin pixel copy/re-upload, fabricated resource location, thread-check bypass or
  dereference of `SerializedSkinImpl::mObject`. Hook/thunk signatures are compile-time checked
  against the installed 26.51.1 client headers; arguments are references/pointers only.
- Both latest 0.3.11 logs rejected all six observed arm skin creations at the old combined
  `skin-owner-thread-unavailable` check, BEFORE image inspection. The broken access boundary,
  not an established RGBA/size rejection, explains the default skins. Those logs cannot tell
  null owner, unset debug marker and different thread apart. New `[arm-skin]` diagnostics split
  these and report native input image metadata, GPU dimensions, geometry, update/revision and
  texture availability; log only selection/owner/state changes, not every probe/frame.
- Admit only loaded/nonmissing handles with 64/128 square textures and native-reported
  `geometry.humanoid.custom` / `geometry.humanoid.customSlim`, whose classic arm UVs were checked
  in the installed vanilla geometry. Preserve Steve/Alex fallback with an explicit reason.
  Persona's composed atlas/layout is NOT established from the SDK/assets; square dimensions
  alone are not sufficient, and general Persona/custom-geometry support is not claimed.
- Observe updates from mod load (including dressing-room updates), retaining only weak
  identities/texture references and metadata outside a draw. No menu-time world service query.
  Existing world/pipeline/resource release drops borrowed handles without unloading the engine's
  texture; only our owned default texture is unloaded. Texture-only changes reuse arm meshes;
  a slim/wide change or invalid mesh rebuilds them. Unchanged fallback avoids repeated PNG I/O.

### 0.3.11 runtime results

- User tested idle/walk/shoot/reload/inspect/put-away: arms animate correctly, no crash reported.
  Persona AND imported classic skins instead showed Steve/Alex; this prompted the skin fix.
- With RTX on, cached arm geometry plus per-draw matrices animates while the CPU-baked/rebuilt
  gun stays static. Strong additional support for the reused-geometry/BLAS cache hypothesis,
  not proof of the exact backend cache key. RTX remains parked; no RTX fix/experiment here.
- Real 120-frame arm CPU means: RTX on 0.032 ms, off 0.028–0.034 ms; each sample reports four
  mesh builds / 480 draw returns. GPU execution is not timed. See `docs/RTX-0.3.10.md`.
- Approved 0.3.11 work committed separately as `ce8c25b`.

### Validation / limitations

- 98 tests / 42,627 assertions pass, including GPU-layout admission without CPU image bytes
  and rejection of unknown/Persona geometry, legacy/nonsquare/unverified dimensions/aliases.
- Server/client release builds passed. Initial deployment was blocked by the running game;
  after closing it, 0.3.12 deployed successfully with DLL/PDB/manifest and both packs verified.
  User tested: arms animate, no crash reported, skin still falls back to Steve. The additional
  diagnostic-only logging above was built/tested but not separately deployed at that point.
  Unit tests do not validate engine hook behavior or Persona composition.
- Skin detection remains 1 Hz. No animation-atlas handling, arbitrary geometry, legacy 64x32
  UV conversion or Persona piece/tint/geometry reconstruction. Borrowed pixels are not modified
  to force base alpha; unusual alpha skins need game validation. Camera/constraint remain
  deferred and are not part of this skin-only patch (supersedes 0.3.11's planned version).

## [0.3.11] - 2026-10-25

### Added

- First-person player arms at TACZ's `lefthand_pos` / `righthand_pos`. Cache each root-to-node
  path; apply the same current gun pose, then Z+180 degrees as LeftHandRender/RightHandRender
  do. Keep vanilla arm-part pivots, 4-wide/3-wide dimensions and distinct modern left-arm UVs;
  no extra left reflection, body scale or vanilla idle/swing motion. Draw after the gun on its
  shared positioning stack, including the outgoing gun's retained put-away pose.
- Standard wide/slim 64x64 and standard-layout 128x128 local skins, including sleeve layers
  inflated by 0.25 pixels. Read the local player's SerializedSkinRef only on its initialized
  owning thread; copy validated RGBA bytes, never retain Player/native skin/image pointers.
  A 1 Hz probe detects changes (up to one second latency) without per-frame image copies.
  Persona, animated/nonstandard geometry/images, or unavailable skin owners use the installed
  game's Steve/Alex PNG, not a guessed Persona atlas. Fallback reason/layout/source are logged.
- Four cached 24-vertex arm/layer meshes per skin change; per-pose work only updates matrices
  and submits at most four draws. Skin textures use unique Raw world/resource/skin serials;
  existing RenderResourceKey release clears arm meshes/materials/texture through the original
  weak TextureGroup, including world exit and pipeline changes. No new native hooks.
- `[arm-perf]` after 120 frames reports CPU mean/max, skin-probe mean, build/upload total,
  matrix/draw mean and counts; GPU execution is explicitly not timed. `[arm-gpu]` identifies
  skin creation, fallback, material readiness and release. Pure AK47 two-path matrix benchmark:
  about 0.00029-0.00040 ms/frame (no game/skin/GPU); game cost is pending the next runtime test.

### Fixed

- Do not draw vanilla hands/items over a partially completed TACZ draw when skin rendering
  fails; valid current gun sessions own the first-person pass. Menu/stale sessions still pass
  through. No additional ItemStack copy or global menu-time client/skin lookup.

### Not yet

- `camera` and `constraint` effects deferred to 0.3.12. Camera needs coordinated world/hand
  camera consumption without changing actual player rotation; a post-setup matrix edit is not
  established to reach all Bedrock render paths. Constraint needs the not-yet-implemented aim
  weight. Both channels remain excluded from ordinary geometry animation, as before.
- RTX static gun investigation parked by user decision; `docs/RTX-0.3.10.md` is retained.
  This is not an RTX fix. No cache-key/BLAS experiment or opaque-by-value detour was added.
- Native arbitrary/Persona geometry, animated skin atlases, legacy 64x32 skins, armor sleeves,
  and Java skin-layer toggle UI are not implemented. Unsupported skins fall back; if even the
  installed default image is unavailable, skip arms with a warning rather than use stale skin.
- Bedrock alpha-test/blend moving-block materials replace Java entitySolid/entityTranslucent;
  only base-arm texels are forced opaque in our private copy. Lighting, partial-alpha sleeves
  and skin/mount alignment require game validation. No full player-body/jacket is rendered.

### Validation

- 97 tests / 42,607 assertions pass: geometry/UVs/normals/slim/sleeves, ancestor transform
  order/visibility, zero/nonfinite scale, skin admission/alpha/hash and animated AK47 placement.
- Server/client release builds passed; the deploy script successfully installed 0.3.11 with
  Minecraft closed. Deployed DLL/PDB/manifest hashes match the client output. Game appearance,
  skin ownership/material behavior and `[arm-perf]` timing await runtime validation.
- Inherited 0.3.10 runtime results and investigation notes are included in this uncommitted
  round. No new commit. See `docs/ARMS-0.3.11.md` for evidence, limitations and runtime checks.

## [0.3.10] - 2026-10-24

### Fixed

- 0.3.9 crashed at the main menu before any world tests could run. The 19:46:23, 19:47:21
  and 19:49:48 traces all point to GunMeshTraceHook forwarding `origin` at the old
  `GunRenderer.cpp:505`; all three minidumps identify `std::bad_variant_access`. LL's client
  header declares Mesh::_renderMesh's by-value TextureList using `brstd::static_vector`, but
  defines that container as an empty placeholder, not the native container ABI. The detour
  therefore corrupted the texture argument even when its gun-only diagnostic branch was
  skipped. Generic menu meshes also use that globally hooked function. This was not a null
  player/resource service or a world-exit cleanup crash.
- Removed the global `_renderMesh` hook completely, including install/uninstall and native
  metadata/call counters. Keep RTX diagnostics at our own fully typed Mesh::renderMesh call
  site, which takes its TextureVariant by const reference; no guessed container layout,
  per-mode bypass or catch-and-continue workaround.
- World-session/snapshot checks now precede client, player and GPU service queries in gun
  rendering and heartbeat diagnostics. Gameplay queries likewise stop before global client
  lookup when no world session exists; recorded client identity is atomic for input readers.
  A live world with a temporarily incomplete graphics pipeline defers cache creation instead
  of caching a failure or submitting through absent services.
- Reviewed all remaining native hooks against the installed 26.51.1 client SDK headers:
  MinecraftGame::$update `void()`, ClientInstance::_requestLeaveGameImpl `void(bool,bool)`,
  ItemInHandRenderer::renderFirstPerson `void(BaseActorRenderContext&, Matrix const&,
  ItemContextFlags)`. Added compile-time signature checks; ItemContextFlags is a fully defined
  uchar enum, not an opaque by-value class. Matching a declaration alone does not make an
  empty SDK container ABI-safe. Leave cleanup requires an active matching recorded session;
  GPU release uses already-owned cache state, never a menu-time global-client query.

### Validation / still pending

- 92 tests / 21,839 assertions pass, including menu/stale-snapshot and incomplete-pipeline
  guards. Native detour ABI behavior requires Minecraft to test; unit tests do not simulate it.
- Server/client release builds passed; `scripts/deploy-client.sh` deployed the 0.3.10 client
  with Minecraft closed. Main-menu and gameplay validation are pending; no commit was made.
- The 0.3.9 texture-lifetime fix and safe `[anim-frame]` / `[gun-render]` / `[gun-gpu]`
  diagnostics remain. Native-call/metadata fields are intentionally no longer emitted;
  `[gun-render]` now says `trace=call-site-only`. RTX animation remains unresolved.
- 0.3.9's in-game feature checklist was blocked by this startup crash; no pink-texture or RTX
  result is claimed. First re-test main menu for 10 seconds, then all world/RTX checks.
  Evidence and the hook/lifecycle audit: `docs/CRASH-0.3.10.md`.

### Follow-up runtime results

- User validated 0.3.10: no main-menu, join/leave or world-switch crash; no pink texture after
  quitting mid-put-away, quitting while holding, or A -> B -> A. RTX-off actions, gun/item
  switches and fast scrolling all passed. RTX-on gun remains visible but static, with audio.
- Latest run `2026-10-24.22.log` confirms pose publishing, hand-hook calls, mesh rebuilds and
  call-site draw returns under both modes, with zero invalid meshes. In world 3, RTX-on:
  3,290 hooks / 3,275 builds / 3,289 draws over 40.03 logged seconds; RTX-off:
  778 / 777 / 777 over 6.02 seconds. Both mode changes release/recreate GPU cache resources.
- RTX backend consumption/cache invalidation is not established by those CPU counters.
  That investigation shipped no speculative RTX code or deployment; detailed findings/diagnostics:
  `docs/RTX-0.3.10.md`. Follow-up results/analysis remain uncommitted after the approved
  combined 0.3.9/0.3.10 commit `1ee753c`.

## [0.3.9] - 2026-10-24

### 0.3.8 in-game results

- Passed: world entry while holding a gun (no crash, draw plays), normal-looking walk/sprint
  rate, blocked left click/R/H during put-away, gun -> empty hand/item/gun and fast scrolling.
  Re-entering after quitting during put-away had correct animation but a magenta gun texture.
  Newly reported pre-existing issue: Ray Tracing shows a static gun despite playing sounds;
  other graphics modes animate.
- Measured in newest run `2026-10-24.16.log`, not theoretical Java speeds:

  | Time / movement | Speed blocks/s | Java delta/tick | Native delta/tick | Distance phase / controller cycles/s | Stable track sample |
  | --- | ---: | ---: | ---: | ---: | ---: |
  | 19:07:05.542 walk | 4.135 | 0.12457 | 0.20762 | 1.2405 / 1.2442 | 0.99 s |
  | 19:07:41.305 run | 5.393 | 0.16216 | 0.27026 | 1.6180 / 1.6251 | 1.00 s |
  | 19:07:42.305 run | 5.537 | 0.16627 | 0.27712 | 1.6611 / 1.6621 | 1.00 s |
  | 19:07:43.310 run | 5.584 | 0.16835 | 0.28058 | 1.6751 / 1.6843 | 1.00 s |

  Native/Java is 1.66663-1.66669 in these windows: native distance phase would be about
  66.67% higher; Java-normalized input is about 40% lower than native. This validates the
  distance-unit cause in these stable samples, not a universal ratio: other logged windows
  (including ones with zero stable-track sampling) differ substantially. These measurements
  do not establish a general Bedrock speed increase over Java; no speed compensation added.

### Fixed

- Cross-world GPU cache ownership: GunRenderer previously cached textures/meshes/materials
  until mod disable, and a cached display bypassed PNG upload on subsequent world joins.
  The log shows world generations 3 -> 5 -> 7 but only one upload in generation 3. Animation
  snapshots own no GPU handles; the stale renderer cache, not the retained Lua VM, was the
  cause-level lifetime error. It also affects the ordinary-held-gun exit path, not just
  mid-put-away exits (the latter was the in-game reproduction; the former still needs testing).
- Release meshes, TexturePtrs, Raw group textures and materials before request-leave tears
  down the world; use the original weakly held texture group, not a newly looked-up group.
  Exit callbacks compare the recorded client identity instead of depending on a still-registered
  global primary client. Start-join/loaded events and a world/client/group/buffer/pipeline cache
  key provide additional invalidation. Runtime texture names include a world/cache serial.
  `[gun-gpu]` logs bind/create/release once per event. This is code-fixed, not yet game-validated.

### RTX investigation — not fixed yet

- Added low-rate `[anim-frame]` heartbeat independent of hand rendering and `[gun-render]`
  counters for hand-hook calls, mesh builds, draw submissions, native Mesh::_renderMesh calls,
  pose/mesh revisions, validity failures, cache keys and render metadata, labelled by the actual
  FrameBuilder RTX/deferred state. The native trace hook forwards all arguments unchanged.
- Checked LL Mesh/FrameBuilder/RenderMetadata/BVH/RTX headers and Lamium CellMesh/GhostRenderer.
  Existing logs cannot distinguish skipped hand rendering, invalid meshes and stale backend
  geometry; most BVH/RTX implementation types are opaque. No RTX root cause or API impossibility
  has been established. No speculative BLAS/cache-key/temporary flag or alternate rendering
  workaround was shipped. The normal Buffered tessellation/draw behavior remains unchanged.

### Validation

- 90 tests / 21,825 assertions pass, including cross-world/address-reuse/pipeline cache keys.
- Server/client release builds passed; `scripts/deploy-client.sh` deployed the 0.3.9 client
  with Minecraft closed. No 0.3.9 commit was made; GPU/game checks are still pending.
- Runtime checks and remaining RTX investigation: `docs/RENDER-0.3.9.md`.

## [0.3.8] - 2026-10-24

### Fixed

- 0.3.7 crashed on world entry before its other features could be tested. Both
  `trace_2026-10-24_18-25-54.log` and `trace_2026-10-24_18-28-10.log` point to the new
  `GunAnimation.cpp:123` ItemStack snapshot copy from refresh -> reveal -> held -> frame.
  The copy constructor resolves the thread-local ItemRegistry after MinecraftGame::update's
  registry scope has unwound. ItemRegistryRef::_lockRegistry finds no live registry and
  deliberately writes `0xDEADC0DE` to address zero. This is a new 0.3.7 regression, not a
  walk-distance/draw-timestamp arithmetic fault or an absent LocalPlayer.
- Animation snapshots now own only parsed gun state and a deep copy of user NBT. No client
  animation ItemStack is constructed, copied or retained, and Lua NBT reads never follow the
  incoming inventory slot or require a live player. Put-away still retains its old VM/data.
- Explicit client-world lifetime: initialize selections and send draw notifications only after
  ClientJoinLevelEvent (onPlayerLoaded); invalidate work on ClientExitLevelEvent. Clear queued
  inputs/reload replies on transition, tag reload/debug/tick/render snapshots with a world
  generation, and reject stale work across leave/rejoin, including reused engine addresses.
- Stop tracked animation audio before onLevelExit tears down the world. Handles are bound to
  their original non-owning engine reference and world generation; cleanup never looks up a
  new engine to stop old numeric handles, or acquires an engine when nothing was played.
- Server selection/draw timestamps were reviewed: they retain value data only, with state
  cleared on disconnect/server stop; no corresponding new registry-lifetime defect was found.

### Validation

- Both release variants build; all 88 tests / 21,816 assertions pass, including new unloaded,
  leave/rejoin and stale-work generation tests. The native registry assertion itself needs
  Minecraft to reproduce; these tests do not claim to simulate the engine.
- The 0.3.8 client was built and deployed by `scripts/deploy-client.sh` to the LeviLauncher
  test installation with the game closed. No commit was made.
- Crash evidence and the lifecycle review: `docs/CRASH-0.3.8.md`. First re-test entry into the
  affected world, then the full 0.3.7 movement/put-away checklist. Gameplay is not yet verified.

## [0.3.7] - 2026-10-24

### 0.3.6 in-game results

- Passed: draw when switching back, standing idle sway, smooth run_end, inspect and its
  interruption, inspect blocked during reload, reload animation/sound sync, and replayed draw
  after switching away/back. Walk/sprint cycles looked faster than Java TACZ.

### Fixed

- Walk-distance input now has an explicit Java definition: capture each actual client tick's
  horizontal displacement, accumulate `distance * 0.6F`, then expose
  `current + (current - previous) * partialTicks`. 0.3.6 fed Bedrock's
  `ActorMovement::getPredictedWalkDist` directly into Java's distance-driven Lua phase without
  establishing equivalent units. Java 1.20.1 Entity.java:734 and TACZ
  GunAnimationStateContext.java:327-341 define the new computation. The native getter's scale
  and Bedrock's actual walking/sprinting speeds are still unmeasured: no claim of an exact
  5/3 excess rate, or that all of the reported difference has been isolated to this input.
- Kept the Java controller's post-seek frame advancement: each script update overwrites phase,
  so this is not another accumulating 1x cycle. Movement inputs remain tick-driven; queued
  ticks now retain individual displacement and movement classifications below 20 FPS.
- About once per second while moving, `[walk-rate]` logs physical speed, Java/native distance
  delta per tick, distance-derived phase rate, and sampled normalized walk/run controller rate.
  Flat-ground theory: 4.317 blocks/s gives 0.12951 Java units/tick and 1.2951 cycles/s;
  5.612 gives 0.16836 and 1.6836. These are examples, not Bedrock measurements.

### Added

- Retain one old gun ItemStack snapshot and Lua/controller instance during put-away, suppressing
  the incoming vanilla hand/item even if the retained mesh fails. Old ammo/NBT stays attached
  to that snapshot; movement still follows the player. Trigger put_away, exit Lua states, keep
  updating/rendering the controller, then reveal only the latest selection and start its draw.
  Rapid scrolling replaces the pending target, never queues VMs or restarts the exit timer.
- Draw/put-away display sounds; animation sounds are handle-tracked and stopped at handoff,
  without stopping gunshots or unrelated game sounds. Shoot/reload/inspect/fire-select are
  locally blocked during retention and the new gun's visible draw.
- Server draw cooldown after LivingEntityDrawGun: carry `min(elapsed draw, previous put-away)`
  into a future draw timestamp; preserve it across switches during put-away; use the Java
  5 ms cooldown window. Observe authoritative selected slots on ticks, selection notifications
  and actions; switching cancels old bursts/reloads. The client cannot submit durations/IDs.
- Computation, rapid-scroll, return-to-old-slot, clear/world-exit and cooldown carry-over tests,
  plus real AK47 Lua phase-rate tests at 30/60/144 FPS and controller playback after exit:
  86 cases / 21,799 assertions passed. Server and client release builds passed; the 0.3.7
  client was deployed with `scripts/deploy-client.sh` to the LeviLauncher test installation.

### Divergences / validation pending

- The active Java retention caller is bundled SimpleBedrockModel 2.2.2 FirstPersonRenderHandler,
  not LocalPlayerDraw's commented-out keep/doPutAway/scheduled draw calls or TACZ's commented
  equip-retention mixin. SBM reveals on the first START tick after the duration; TACZ's +50 ms
  is a separate state-machine reinitialization guard. This port deliberately retains duration
  **plus a fixed 50 ms**, then hands off on a frame, as requested (AK47: 570 + 50 = 620 ms).
  The client waits for the full visible new draw, even when Java's server formula ends sooner.
- Endpoint displacement per tick approximates Java's sum of Entity.move displacements; a
  teleport/correction can enter the distance sample. Riding, teleports and unusual movement
  need further testing. No movement-speed multiplier was added to hide Bedrock/Java differences.
- Visual/sound suppression, actual native scale, multiplayer ordering and 0.3.7 game feel still
  require in-game testing. Details, source evidence and test checklist: `docs/ANIMATION-0.3.7.md`.

## [0.3.6] - 2026-10-24

### Added

- TACZ Lua animation state machines replace the temporary C++ driver, after
  LuaStateMachineFactory / LuaAnimationState / AnimationStateMachine. Asset modules use
  `<namespace>_<path>` in package.preload; initialize, states, entry/update/exit and nested
  trigger dispatch run the unmodified default / AK47 scripts (and the other default-pack guns).
- Game-independent AnimationController / DiscreteTrackArray / ObjectAnimationRunner semantics:
  ordered track lines, overlapping additive gun kicks, loop / hold / stop, pause / seek,
  quaternion cross-fades and TACZ's actual `1 - (1 - t)^4` transition easing. Sound keyframes
  now run on those same timelines instead of the separate reload scheduler.
- GunAnimationStateContext reads ammo / barrel / fire mode / cooldown / reload state and native
  movement input, walk distance, ground, crouch and sprint state. Movement inputs are dispatched
  from ClientLevelTickEvent; state updates and animation evaluation stay per frame.
- H inspects, following LocalPlayerInspect's state-lock checks. Draw, shoot, reload,
  cancel_reload, fire_select, idle/walk/run and put_away inputs are dispatched to Lua. Fire mode
  is predicted locally until sync; draw time locks local actions. `/tacz anim <name>` now plays
  one debug override and returns control to the continuously updating state machine.
- Internal rifle/pistol fallback animations and the default state-machine script are embedded
  from TACZ's original assets; gun packs override them. Display state_machine_param and a
  read-only primitive/compound NBT accessor are available to scripts.
- A separate animation Lua VM with text/preload-only loading and an instruction budget per
  invocation, isolated per held-gun session. LuaJ compatibility shims provide unpack, math.pow,
  bit32 and integral number formatting. Script errors identify the module and fall back to
  static_idle, not a game crash.
- Controller / sandbox / real-pack sequence tests; all 54 default-pack guns' state machines
  initialize and accept action inputs (76 cases total).

### Not yet

- Delaying Bedrock's actual item switch for put_away_time: put_away and exit are dispatched,
  but selection changes immediately, so the old gun is not kept onscreen for the holster animation.
- Aiming, crawl, slide, heat, charge and attachments (including extended-magazine modifiers)
  return neutral context values; manual-action bolt and melee gameplay inputs are not wired.
- Arms, camera/constraint bone listeners, functional additional-magazine rendering and shell
  ejection rendering. Crosshair-hide flags and shell-window requests are stored/logged only.
- glTF animations and spherical interpolation on non-rotation channels remain unsupported.
- Lua module globals shared across gun-selection sessions are not retained: a fresh animation
  VM isolates a faulty pack from the next selection instead of sharing Java's asset-script VM.

## [0.3.5] - 2026-10-24

### Added

- First-person bone animation playback after TACZ's AnimationKeyframesSerializer,
  Animations, ObjectAnimationChannel and CustomInterpolator: linear / Catmull-Rom spline,
  pre/post keyframes, scalar scale, translation units and additional rotation / scale after
  the rest pose (BedrockPart and ModelTranslate/Rotate/ScaleListener).
- Temporary C++ tracks driven by the existing MinecraftGame::update frame hook: looping
  static_idle, draw on selection, tactical / empty reload, additive shoot kick. Named debug
  playback via `/tacz anim <name>`; unknown names list the held gun's clips in the client log.
- Pack animation loading and missing-name fallback via default_animation / use_default_animation
  when the referenced file is present in a gun pack. Loop / hold / stop playback boundaries,
  real AK47 parsing, rest-pose regression and interpolation tests (57 cases total).
- Mesh rebuild CPU timing logged once after 120 changing poses; static poses reuse the mesh.

### Not yet

- Lua animation state machine / transitions (0.3.6), player arms and camera / constraint
  listeners (0.3.7), aiming / sprint / fire-select animation tracks.
- Bundled rifle_default / pistol_default animation assets (use_default_animation currently
  needs those files in a gun pack), glTF animations, spherical interpolation on non-rotation
  channels, functional additional-magazine rendering. Unsupported Molang is logged and skipped
  (string vector components become zero, as in TACZ).

## [0.3.4] - 2026-10-24

### Added

- Reload (R, TACZ's default key), after LivingEntityReload / LocalPlayerReload:
  - The server runs the gun's Lua logic script every tick (AK47: `xmag_reload_logic.lua` with
    its `script_param` timings), or TACZ's default reload when a gun has no script. Tactical
    reload keeps the chambered round; empty reload chambers one from the new magazine.
  - The reload state is sent to the client on every change; no shooting while reloading,
    switching weapon stops the reload, pulling the trigger sends TACZ's interrupt.
  - The client plays the reload animation's sound keyframes (magout, magin, ...) at their times.
- Embedded Lua 5.4 + sol2 (`src/lua/GunLogic.*`) after TACZ's ScriptManager: modules in
  `package.preload` as `<ns>_<path>`, TACZ's reload-state and fire-mode constants, sandboxed
  (no io/os/file loading/bytecode, instruction limit per call). All 10 default-pack gun logic
  scripts load.
- Ammo: items carrying TACZ's `AmmoId` NBT count as ammo; survival reloads take them from the
  inventory, creative reloads are free. `/tacz ammo <count>` gives ammo for the held gun
  (placeholder look: iron nugget).
- Probe HUD shows reserve ammo and reload state; the server ping moved to Ctrl+P.
- Unit tests: reload timelines (default and AK47 script), sandbox, animation sound keyframes
  (42 cases total).

## [0.3.3] - 2026-10-23

### Fixed

- Uneven full-auto fire rate (0.3.2 test: intervals jumped between 50, 100 and 150 ms). The
  trigger was polled through LeviLamina's ClientThreadExecutor, which only runs once per 50 ms
  client tick. It now runs every frame from a `MinecraftGame::update` hook (as Lamium does), and
  burst follow-up sounds are timed per frame too. The frame hook rate is logged once per world.

### Changed

- Bullets pass through iron bars, fences, fence gates and leaves, as TACZ's
  `tacz:bullet_ignore` block tag does (matched by block name; Bedrock has no block tags).
- Bullet entity collision box is 0.0625 x 0.0625, TACZ's entity size. Hit detection does not
  use it (bullets are rays, as in TACZ). Pack change: restart the game.

## [0.3.2] - 2026-10-23

### Added

- Shooting (`src-server/server/Shooter.cpp`, `src-client/client/gameplay/ClientShooter.cpp`,
  rules in `src/gun/ShootRules.h`), following TACZ's ShootKey / LocalPlayerShoot /
  LivingEntityShoot / ModernKineticGunScriptAPI.shootOnce:
  - Holding the left button fires at the gun's rate in AUTO (and BURST with continuous_shoot);
    SEMI and BURST need a new press. G cycles the fire mode (TACZ's default key).
  - The client checks its cooldown, plays the shoot / dry-fire / fire-select sound right away
    and sends a timestamped shoot packet; the server checks the cooldown (5 ms window), the
    client clock (±300 ms), chambers a round for closed bolts, consumes ammo per bolt type and
    fires. Bursts spread their rounds over server ticks.
  - Bullet spread from TACZ's inaccuracy (stand / move / sneak, fire mode addends) with
    vanilla's triangular jitter; bullets inherit the shooter's motion.
  - Bullet speed now includes TACZ's default global modifier (x2): the AK47 flies 25 blocks/tick.
- Gun item state uses TACZ's NBT encodings (`src/nbt/GunItem.*`): `GunFireMode` as the enum
  name, `HasBulletInBarrel` as a byte. `/tacz setgun` hands the gun out as TACZ's creative tab
  does: first fire mode, full magazine, round chambered.
- Display sounds get TACZ's defaults (`dry_fire`, `fire_select`, hit and melee sounds).
- Unit tests for the shooting rules (36 cases total).

### Changed

- The probe no longer fires on click; R still pings the server, and the HUD shows fire mode
  and chamber state.

### Not yet

- Reload, bolt action, aiming, draw / sprint locks, heat, Lua `shoot` overrides.

## [0.3.1] - 2026-10-23

### Added

- Bullets hit entities (`src-server/server/BulletSystem.cpp`, `src/gun/BulletHit.h`): each tick
  the path up to the first block is tested against mobs and players with TACZ's fixed hitbox
  (stretched along and shifted back against the target's motion, +1/16 for standing players),
  nearest first, up to `pierce` targets.
- TACZ damage on hit: distance falloff, headshot multiplier (eye height ± 0.25), armour-ignore
  split into an armour-reduced projectile part and a part with a cause the game does not reduce
  by armour (chosen at runtime), shotgun pellets, ignite, knockback. The hurt cooldown is
  cleared before each part, as in TACZ, so full-auto fire is not absorbed.
- Damage is attributed to the shooter (`ActorDamageByChildActorSource`); hit details are
  logged and shown on the probe HUD.
- Unit tests for hit geometry (28 cases total).

### Not yet

- Player-vs-player latency rewind, configured headshot boxes, explosions, spread.

## [0.3.0] - 2026-10-23

Technical validation phase complete: all six items in `docs/VALIDATION.md` pass in single-player
(custom packets, item NBT, input interception, first-person model rendering, sound playback,
server-driven bullet entity). Next phase: gun logic implementation.

### Changed

- 0.2.6 test result: bullets are visible at full speed, disappear on the block they hit and
  leave nothing behind; `moveTo` and `teleport` sync look the same, `moveTo` stays the default.

## [0.2.6] - 2026-10-23

### Added

- Bullet entity probe: a minimal behavior pack (`packs/behavior_packs/tacz_bp`, entity
  `tacz:bullet` with no physics, damage or AI of its own) and resource pack
  (`packs/resource_packs/tacz_rp`, a small yellow cube). LeviLamina loads both from the mod
  folder automatically.
- Server bullet system (`src-server/server/BulletSystem.cpp`): firing spawns a bullet that the
  mod moves every server tick with TACZ's motion model (speed / 20 blocks per tick, then drag
  and gravity) and removes on the first block hit, on expiry or in unloaded chunks.
- `src/gun/BulletPhysics.h` with unit tests (24 cases total).
- `/tacz bdebug <moveMode> <speedScale>`: entity sync via `moveTo` (0) or `teleport` (1), and a
  speed multiplier to watch bullets in slow motion.
- `scripts/deploy-client.sh` also deploys the packs.

## [0.2.5] - 2026-10-23

### Added

- Gun pack sound playback (client, `src-client/client/sound`): `tacz_sounds/<path>.ogg` is read
  from the gun pack and played through `SoundEngine::playFromMemory`; no resource pack needed.
- Gun display `sounds` map is parsed. Probe: left click plays the held gun's `shoot` sound,
  R plays `fire_select`.

### Fixed

- Displays with an empty sound id (`"inspect": ""`, used by fn_fal, hk_mk23, spas_12) failed to
  load, so those three guns had no display. Empty ids are now skipped, as in TACZ.

## [0.2.4] - 2026-10-23

### Changed

- First-person gun quads are single-sided by default (0.2.3 test: no missing faces), halving
  the mesh size. `/tacz rdebug 6 1` turns two-sided drawing back on for diagnosis.
- Technical validation item 4 (first-person model replacement) recorded as passed in
  `docs/VALIDATION.md`.

## [0.2.3] - 2026-10-23

### Changed

- First-person gun now renders with the textured moving-block alphatest material by default
  (confirmed visible and correctly oriented in the 0.2.2 test).
- The gun transform is multiplied onto the current world matrix, which during the first-person
  pass holds the inverse view rotation. The view matrix is never replaced.
- `/tacz rdebug <material> <twoSided>`: the placement argument is gone.

### Fixed

- Crash when the first-person gun was drawn with a replaced view matrix (0.2.2, placements 0
  and 1: null read inside the renderer). That code path is removed.

## [0.2.2] - 2026-10-23

### Changed

- First-person gun render diagnostics: `/tacz rdebug <material> <placement> <twoSided>` switches
  between 7 materials and 3 placements at runtime and logs camera and matrix state once per
  change. Defaults: renderer static material, camera-basis placement, two-sided quads.
- `scripts/deploy-client.sh` builds the client and only copies it if the build succeeded and the
  manifest says `client`.

### Fixed

- 0.2.1 test result: the gun was not visible in first person (mesh, texture and material were all
  created; the cause is being narrowed down with the diagnostics above).

## [0.2.1] - 2026-10-23

### Added

- First-person gun rendering probe (client): while holding a gun (`/tacz setgun`), the vanilla
  first-person pass is replaced by the gun's TACZ model and texture read from the gun pack.
  Rest pose only: no animation, no arms, no aiming.
- Bedrock geometry loader matching TACZ's conversions (`src/model`): pivots, per-face and box UV,
  inflate, mirror, rotated cubes, `_illuminated` bones, idle_view positioning.
- Gun display files (`assets/<ns>/display/guns`) are loaded; packs stay open for asset reads.
- Unit tests for the geometry loader (19 cases total).

## [0.2.0] - 2026-10-23

### Added

- Gun pack loader for the TACZ format (`src/pack`): scans `mods/tacz/gunpacks/` for folder packs
  with `gunpack.meta.json`, parses gun index/data and ammo index with TACZ's defaults and
  validation, and collects `data/<ns>/scripts/*.lua`. Loads all 54 guns of the default pack.
- Damage and rate-of-fire calculations matching TACZ (`src/gun/GunStats.h`): distance falloff,
  headshot multiplier, armour-ignore split, shotgun pellet split, shoot interval.
- Unit tests (`tacz-tests` target, doctest).
- `/tacz packs` command; `/tacz setgun` now checks the gun id against loaded packs.

## [0.1.2] - 2026-10-23

### Fixed

- `/tacz nbt` output is also written to the log (chat output from custom commands is not shown
  in single-player).

## [0.1.1] - 2026-10-23

### Added

- Technical-validation probe: custom client/server packets, gun NBT read/write and sync,
  swallowing vanilla left-click while holding a gun, debug HUD text. Verified in single-player.

## [0.1.0] - 2026-10-23

### Added

- Project set up from the LeviLamina mod template: server and client variants, GPL-3.0 licence.
