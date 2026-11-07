# SerializedName declaration differences

Extraction is static; declarations show initializers, not full getter/serializer semantics.

| Java path | JSON field | 1.1.8 | 1.2.0 |
|---|---|---|---|
| `src/main/java/com/tacz/guns/client/resource/pojo/PackInfo.java` | `logo` | `(absent)` | `String logo` |
| `src/main/java/com/tacz/guns/client/resource/pojo/animation/bedrock/BedrockAnimation.java` | `particle_effects` | `(absent)` | `ParticleEffectKeyframes particleEffects` |
| `src/main/java/com/tacz/guns/client/resource/pojo/display/ammo/AmmoDisplay.java` | `enable_bullet_hole` | `(absent)` | `boolean bulletHoleEnabled = true` |
| `src/main/java/com/tacz/guns/client/resource/pojo/display/ammo/AmmoDisplay.java` | `hit_block_particle_count` | `(absent)` | `Integer hitBlockParticleCount` |
| `src/main/java/com/tacz/guns/client/resource/pojo/display/ammo/AmmoDisplay.java` | `hit_surface_particles` | `(absent)` | `List<HitSurfaceParticle> hitSurfaceParticles` |
| `src/main/java/com/tacz/guns/client/resource/pojo/display/ammo/HitSurfaceParticle.java` | `alpha` | `(absent)` | `Float alpha` |
| `src/main/java/com/tacz/guns/client/resource/pojo/display/ammo/HitSurfaceParticle.java` | `color` | `(absent)` | `String color` |
| `src/main/java/com/tacz/guns/client/resource/pojo/display/ammo/HitSurfaceParticle.java` | `count` | `(absent)` | `int count = 1` |
| `src/main/java/com/tacz/guns/client/resource/pojo/display/ammo/HitSurfaceParticle.java` | `count_max` | `(absent)` | `Integer countMax` |
| `src/main/java/com/tacz/guns/client/resource/pojo/display/ammo/HitSurfaceParticle.java` | `count_min` | `(absent)` | `Integer countMin` |
| `src/main/java/com/tacz/guns/client/resource/pojo/display/ammo/HitSurfaceParticle.java` | `count_range` | `(absent)` | `List<Integer> countRange` |
| `src/main/java/com/tacz/guns/client/resource/pojo/display/ammo/HitSurfaceParticle.java` | `life_time` | `(absent)` | `int lifeTime = 20` |
| `src/main/java/com/tacz/guns/client/resource/pojo/display/ammo/HitSurfaceParticle.java` | `name` | `(absent)` | `String name` |
| `src/main/java/com/tacz/guns/client/resource/pojo/display/ammo/HitSurfaceParticle.java` | `normal_speed` | `(absent)` | `float normalSpeed = 0.08f` |
| `src/main/java/com/tacz/guns/client/resource/pojo/display/ammo/HitSurfaceParticle.java` | `random_offset` | `(absent)` | `float randomOffset = 0.0f` |
| `src/main/java/com/tacz/guns/client/resource/pojo/display/ammo/HitSurfaceParticle.java` | `random_speed` | `(absent)` | `float randomSpeed = 0.02f` |
| `src/main/java/com/tacz/guns/client/resource/pojo/display/ammo/HitSurfaceParticle.java` | `scale` | `(absent)` | `Float scale` |
| `src/main/java/com/tacz/guns/client/resource/pojo/display/ammo/HitSurfaceParticle.java` | `spread_angle` | `(absent)` | `float spreadAngle = 30.0f` |
| `src/main/java/com/tacz/guns/client/resource/pojo/display/ammo/HitSurfaceParticle.java` | `surface_offset` | `(absent)` | `float surfaceOffset = 0.03f` |
| `src/main/java/com/tacz/guns/client/resource/pojo/display/attachment/AttachmentDisplay.java` | `idle_scope_height_adjust` | `(absent)` | `float idleScopeHeightAdjust = 0` |
| `src/main/java/com/tacz/guns/client/resource/pojo/display/attachment/AttachmentDisplay.java` | `mode` | `(absent)` | `String variantMode = "replace"` |
| `src/main/java/com/tacz/guns/client/resource/pojo/display/attachment/AttachmentDisplay.java` | `mount_offset` | `(absent)` | `Vector3f mountOffset` |
| `src/main/java/com/tacz/guns/client/resource/pojo/display/attachment/AttachmentDisplay.java` | `muzzle_flash_offset` | `(absent)` | `float muzzleFlashOffset = 0.0f` |
| `src/main/java/com/tacz/guns/client/resource/pojo/display/attachment/AttachmentDisplay.java` | `scope_lens` | `(absent)` | `ScopeLensConfig scopeLens = new ScopeLensConfig()` |
| `src/main/java/com/tacz/guns/client/resource/pojo/display/attachment/AttachmentDisplay.java` | `sounds` | `Map<String, ResourceLocation> sounds = Maps.newHashMap()` | `Map<String, SoundData> sounds = Maps.newHashMap()` |
| `src/main/java/com/tacz/guns/client/resource/pojo/display/attachment/ScopeLensConfig.java` | `aberration` | `(absent)` | `float aberration = 0.007f` |
| `src/main/java/com/tacz/guns/client/resource/pojo/display/attachment/ScopeLensConfig.java` | `distortion` | `(absent)` | `float distortion = 0.05f` |
| `src/main/java/com/tacz/guns/client/resource/pojo/display/attachment/ScopeLensConfig.java` | `edge_width` | `(absent)` | `float edgeWidth = 0.35f` |
| `src/main/java/com/tacz/guns/client/resource/pojo/display/attachment/ScopeLensConfig.java` | `tint` | `(absent)` | `String tint = "#70AEE8"` |
| `src/main/java/com/tacz/guns/client/resource/pojo/display/attachment/ScopeLensConfig.java` | `tint_strength` | `(absent)` | `float tintStrength = 0.2f` |
| `src/main/java/com/tacz/guns/client/resource/pojo/display/attachment/ScopeLensConfig.java` | `vignette_strength` | `(absent)` | `float vignetteStrength = 1.0f` |
| `src/main/java/com/tacz/guns/client/resource/pojo/display/attachment/ScopeLensConfig.java` | `vignette_width` | `(absent)` | `float vignetteWidth = 0.35f` |
| `src/main/java/com/tacz/guns/client/resource/pojo/display/attachment/ScopeLensConfig.java` | `vision_gain` | `(absent)` | `float visionGain = 3.0f` |
| `src/main/java/com/tacz/guns/client/resource/pojo/display/attachment/ScopeLensConfig.java` | `vision_mode` | `(absent)` | `ScopeVisionMode visionMode = ScopeVisionMode.NORMAL` |
| `src/main/java/com/tacz/guns/client/resource/pojo/display/attachment/ScopeLensConfig.java` | `vision_noise` | `(absent)` | `float visionNoise = 0.025f` |
| `src/main/java/com/tacz/guns/client/resource/pojo/display/gun/AdsPreset.java` | `ads_fov` | `(absent)` | `@Nullable AdsFov fov` |
| `src/main/java/com/tacz/guns/client/resource/pojo/display/gun/AdsPreset.java` | `ads_path` | `(absent)` | `@Nullable AdsPath path` |
| `src/main/java/com/tacz/guns/client/resource/pojo/display/gun/GunAmmo.java` | `enable_bullet_hole` | `(absent)` | `Boolean bulletHoleEnabled = null` |
| `src/main/java/com/tacz/guns/client/resource/pojo/display/gun/GunAmmo.java` | `hit_surface_particles` | `(absent)` | `List<HitSurfaceParticle> hitSurfaceParticles = null` |
| `src/main/java/com/tacz/guns/client/resource/pojo/display/gun/GunDisplay.java` | `ads_fov` | `(absent)` | `AdsFov adsFov` |
| `src/main/java/com/tacz/guns/client/resource/pojo/display/gun/GunDisplay.java` | `ads_path` | `(absent)` | `AdsPath adsPath` |
| `src/main/java/com/tacz/guns/client/resource/pojo/display/gun/GunDisplay.java` | `ads_preset` | `(absent)` | `ResourceLocation adsPreset` |
| `src/main/java/com/tacz/guns/client/resource/pojo/display/gun/GunDisplay.java` | `model_fov` | `(absent)` | `float modelFov = 70f` |
| `src/main/java/com/tacz/guns/client/resource/pojo/display/gun/GunDisplay.java` | `sounds` | `Map<String, ResourceLocation> sounds` | `Map<String, SoundData> sounds` |
| `src/main/java/com/tacz/guns/client/resource/pojo/display/gun/MuzzleFlash.java` | `first_person_flash` | `(absent)` | `ResourceLocation firstPersonFlash = DEFAULT_FIRST_PERSON_FLASH` |
| `src/main/java/com/tacz/guns/client/resource/pojo/display/gun/MuzzleFlash.java` | `first_person_smoke` | `(absent)` | `ResourceLocation firstPersonSmoke = DEFAULT_FIRST_PERSON_SMOKE` |
| `src/main/java/com/tacz/guns/client/resource/pojo/display/gun/MuzzleFlash.java` | `flash_light_level` | `(absent)` | `int flashLightLevel = 15` |
| `src/main/java/com/tacz/guns/client/resource/pojo/display/gun/MuzzleFlash.java` | `initial_speed_scale` | `(absent)` | `float initialSpeedScale = 1.0f` |
| `src/main/java/com/tacz/guns/client/resource/pojo/display/gun/MuzzleFlash.java` | `smoke_direction` | `(absent)` | `JsonElement smokeDirection = null` |
| `src/main/java/com/tacz/guns/client/resource/pojo/display/gun/MuzzleFlash.java` | `smoke_directions` | `(absent)` | `JsonElement smokeDirections = null` |
| `src/main/java/com/tacz/guns/client/resource/pojo/display/gun/MuzzleFlash.java` | `smoke_particle_count` | `(absent)` | `float smokeParticleCount = 0f` |
| `src/main/java/com/tacz/guns/client/resource/pojo/display/gun/MuzzleFlash.java` | `smoke_scale` | `(absent)` | `float smokeScale = 0f` |
| `src/main/java/com/tacz/guns/client/resource/pojo/display/gun/MuzzleFlash.java` | `smoke_spread` | `(absent)` | `Float smokeSpread = null` |
| `src/main/java/com/tacz/guns/client/resource/pojo/display/gun/MuzzleFlash.java` | `smoke_spread_angle` | `(absent)` | `Float smokeSpreadAngle = null` |
| `src/main/java/com/tacz/guns/client/resource/pojo/display/gun/MuzzleFlash.java` | `third_person_flash` | `(absent)` | `ResourceLocation thirdPersonFlash = DEFAULT_THIRD_PERSON_FLASH` |
| `src/main/java/com/tacz/guns/client/resource/pojo/display/gun/MuzzleFlash.java` | `third_person_smoke` | `(absent)` | `ResourceLocation thirdPersonSmoke = DEFAULT_THIRD_PERSON_SMOKE` |
| `src/main/java/com/tacz/guns/client/resource/pojo/display/gun/MuzzleFlash.java` | `type` | `(absent)` | `Type type = Type.DEFAULT` |
| `src/main/java/com/tacz/guns/client/resource/pojo/display/gun/Rangefinder.java` | `impact_prediction_color` | `(absent)` | `String impactPredictionColor = "#FFFFFF"` |
| `src/main/java/com/tacz/guns/client/resource/pojo/display/gun/Rangefinder.java` | `impact_prediction_scale` | `(absent)` | `float impactPredictionScale = 1.0f` |
| `src/main/java/com/tacz/guns/client/resource/pojo/display/gun/Rangefinder.java` | `max_distance` | `(absent)` | `float maxDistance = 512.0f` |
| `src/main/java/com/tacz/guns/client/resource/pojo/display/gun/Rangefinder.java` | `refresh_tick` | `(absent)` | `int refreshTick = 2` |
| `src/main/java/com/tacz/guns/client/resource/pojo/display/gun/Rangefinder.java` | `show_impact_prediction` | `(absent)` | `boolean showImpactPrediction = false` |
| `src/main/java/com/tacz/guns/client/resource/pojo/display/gun/ShellEjection.java` | `model` | `(absent)` | `ResourceLocation modelLocation` |
| `src/main/java/com/tacz/guns/client/resource/pojo/display/gun/ShellEjection.java` | `texture` | `(absent)` | `ResourceLocation modelTexture` |
| `src/main/java/com/tacz/guns/client/resource/pojo/display/gun/TextShow.java` | `rangefinder` | `(absent)` | `Rangefinder rangefinder` |
| `src/main/java/com/tacz/guns/resource/pojo/AttachmentIndexPOJO.java` | `builtin_attachment` | `(absent)` | `boolean builtinAttachment = false` |
| `src/main/java/com/tacz/guns/resource/pojo/AttachmentVariantIndexPOJO.java` | `data` | `(absent)` | `ResourceLocation data` |
| `src/main/java/com/tacz/guns/resource/pojo/AttachmentVariantIndexPOJO.java` | `display` | `(absent)` | `ResourceLocation display` |
| `src/main/java/com/tacz/guns/resource/pojo/AttachmentVariantIndexPOJO.java` | `name` | `(absent)` | `String name` |
| `src/main/java/com/tacz/guns/resource/pojo/AttachmentVariantIndexPOJO.java` | `sort` | `(absent)` | `int sort` |
| `src/main/java/com/tacz/guns/resource/pojo/AttachmentVariantIndexPOJO.java` | `target_tags` | `(absent)` | `List<ResourceLocation> targetTags = new ArrayList<>()` |
| `src/main/java/com/tacz/guns/resource/pojo/AttachmentVariantIndexPOJO.java` | `targets` | `(absent)` | `List<ResourceLocation> targets = new ArrayList<>()` |
| `src/main/java/com/tacz/guns/resource/pojo/AttachmentVariantIndexPOJO.java` | `tooltip` | `(absent)` | `String tooltip` |
| `src/main/java/com/tacz/guns/resource/pojo/GunIndexPOJO.java` | `has_unload_ammo_script` | `(absent)` | `boolean hasUnloadAmmoScript` |
| `src/main/java/com/tacz/guns/resource/pojo/SlotAdapterIndexPOJO.java` | `allowed_attachments` | `(absent)` | `List<String> allowedAttachments = new ArrayList<>()` |
| `src/main/java/com/tacz/guns/resource/pojo/SlotAdapterIndexPOJO.java` | `data` | `(absent)` | `ResourceLocation data` |
| `src/main/java/com/tacz/guns/resource/pojo/SlotAdapterIndexPOJO.java` | `display` | `(absent)` | `ResourceLocation display` |
| `src/main/java/com/tacz/guns/resource/pojo/SlotAdapterIndexPOJO.java` | `name` | `(absent)` | `String name` |
| `src/main/java/com/tacz/guns/resource/pojo/SlotAdapterIndexPOJO.java` | `slot` | `(absent)` | `AttachmentType slot` |
| `src/main/java/com/tacz/guns/resource/pojo/SlotAdapterIndexPOJO.java` | `sort` | `(absent)` | `int sort` |
| `src/main/java/com/tacz/guns/resource/pojo/SlotAdapterIndexPOJO.java` | `tooltip` | `(absent)` | `String tooltip` |
| `src/main/java/com/tacz/guns/resource/pojo/data/attachment/AttachmentData.java` | `flash_hider` | `(absent)` | `Float flashHider = null` |
| `src/main/java/com/tacz/guns/resource/pojo/data/attachment/AttachmentData.java` | `smoke_count_scale` | `(absent)` | `Float smokeCountScale = null` |
| `src/main/java/com/tacz/guns/resource/pojo/data/attachment/AttachmentData.java` | `smoke_direction` | `(absent)` | `JsonElement smokeDirection = null` |
| `src/main/java/com/tacz/guns/resource/pojo/data/attachment/AttachmentData.java` | `smoke_directions` | `(absent)` | `JsonElement smokeDirections = null` |
| `src/main/java/com/tacz/guns/resource/pojo/data/attachment/AttachmentData.java` | `smoke_hider` | `(absent)` | `Float smokeHider = null` |
| `src/main/java/com/tacz/guns/resource/pojo/data/attachment/AttachmentData.java` | `smoke_speed_scale` | `(absent)` | `Float smokeSpeedScale = null` |
| `src/main/java/com/tacz/guns/resource/pojo/data/attachment/AttachmentData.java` | `smoke_spread` | `(absent)` | `Float smokeSpread = null` |
| `src/main/java/com/tacz/guns/resource/pojo/data/attachment/AttachmentData.java` | `smoke_spread_angle` | `(absent)` | `Float smokeSpreadAngle = null` |
| `src/main/java/com/tacz/guns/resource/pojo/data/gun/GunData.java` | `allow_ammo_unload` | `(absent)` | `boolean allowAmmoUnload = false` |
| `src/main/java/com/tacz/guns/resource/pojo/data/gun/GunData.java` | `builtin_attachments` | `Map<AttachmentType, ResourceLocation> builtInAttachments = Maps.newHashMap()` | `Map<AttachmentType, BuiltInAttachment> builtInAttachments = Maps.newHashMap()` |
| `src/main/java/com/tacz/guns/resource/pojo/data/gun/GunData.java` | `force_aim_exit_on_bolt` | `(absent)` | `boolean forceAimExitOnBolt = false` |
| `src/main/java/com/tacz/guns/resource/pojo/data/gun/GunData.java` | `force_aim_exit_on_reload` | `(absent)` | `boolean forceAimExitOnReload = false` |
| `src/main/java/com/tacz/guns/resource/pojo/data/gun/GunData.java` | `recoil_push` | `(absent)` | `GunRecoilPushData recoilPushData = null` |
| `src/main/java/com/tacz/guns/resource/pojo/data/gun/GunHeatData.java` | `inventory_cooling_per_tick` | `(absent)` | `float inventoryCoolingPerTick = 0f` |
| `src/main/java/com/tacz/guns/resource/pojo/data/gun/GunRecoilPushData.java` | `air_strength` | `(absent)` | `double airStrength = 0.0D` |
| `src/main/java/com/tacz/guns/resource/pojo/data/gun/GunRecoilPushData.java` | `crawl_strength` | `(absent)` | `Double crawlStrength = null` |
| `src/main/java/com/tacz/guns/resource/pojo/data/gun/GunRecoilPushData.java` | `ground_strength` | `(absent)` | `double groundStrength = 0.0D` |
| `src/main/java/com/tacz/guns/resource/pojo/data/gun/GunRecoilPushData.java` | `per_projectile` | `(absent)` | `boolean perProjectile = false` |
| `src/main/java/com/tacz/guns/resource/pojo/data/gun/GunRecoilPushData.java` | `projectile_multiplier` | `(absent)` | `double projectileMultiplier = 1.0D` |
| `src/main/java/com/tacz/guns/resource/pojo/data/gun/GunRecoilPushData.java` | `sneak_strength` | `(absent)` | `Double sneakStrength = null` |
