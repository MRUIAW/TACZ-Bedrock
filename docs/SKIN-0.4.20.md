# Classic player arms — 0.4.20

Implemented for Minecraft Windows 1.26.51.01 / LeviLamina 26.51.9;
**pending live acceptance**. The active client SDK is package
`f04924d4f7ae4527a4fb879ce97dfc54`. No additional native hook was introduced.

## Selection and ownership

`GunRenderer`'s existing owning `renderFirstPerson` pass supplies its
`IClientInstance` and exact `getLocalPlayer()`. `SkinTextureSource` reads
`Player::mSkin`, then its typed `SerializedSkinRef::mSkinImpl`. Before accessing
`ThreadOwner::mObject`, require an initialized marker for the current thread.
An unset/different thread, missing owner, or empty full ID selects default arms.

The typed route is const `client.getServerData()` ->
`Minecraft::getEntityRegistry()` -> const `EntityRegistry::mRegistry` -> existing
`ClientSkin` storage. The const view does not create storage and skips tombstones.
This is a skin-resource registry, not a component lookup on the player entity.

Every enumerated serialized owner must be readable on this thread. Exact full-ID
equality and shared-control-block identity must agree. Zero/multiple matches,
owner/ID disagreement, nonpositive reference count, subclient mismatch, or
conflicting stored/current arm metadata selects default immediately. The owner
and subclient checks are conservative restrictions: native full-ID reuse alone
does not prove that all clone or split-screen paths preserve them. A readable
unrelated entry is skipped; an unreadable entry makes uniqueness uncertain.

There is no one-second probe, event snapshot lookup, or cross-frame native skin
cache. Each draw starts with an empty result and reacquires current resources.
An update in progress or observer revision change rejects the selection.
The copied `ClientTexture` and shared `BedrockTextureData` live only through the
synchronous arm submission. TACZ never unloads the engine's skin texture.

## Readiness and supported layouts

All checks must pass before binding the native color texture:

- Unique association with the current local player as above.
- `ClientSkin::mInitialized`, no `mIsLoadingGeometry`, non-null geometry owner.
- Current and stored skins reject Persona pieces, custom geometry JSON,
  animation metadata/images; reject animated native texture arrays.
- `ClientSkinInfoData::mValid`, non-null color `mBedrockTextureData`, LoadedBit,
  non-missing texture, and supported dimensions.
- The typed `ClientTexture::mResourcePointerBlock` has an atomic valid marker,
  non-null typed `mResource`, and a non-monostate texture variant. A resolved
  texture variant additionally needs its valid block and non-null resource.

The SDK declares `ResourceBlockTemplate::get()` without a linkable template
definition. Read its public, complete typed `mResource` instead; no layout shim,
raw offset, placeholder cast, custom template definition, or RVA is used.

`ArmSizeType::Slim` must agree with `geometry.humanoid.customSlim`;
`Wide` must agree with `geometry.humanoid.custom`. Unknown, Count, invalid values,
empty names and conflicts are rejected. Dimensions never determine arm width.
Alex is the fallback only for this confirmed Slim pair; otherwise Steve.

Square 64x64 and 128x128 atlases share normalized modern UVs. A 64x32 legacy
atlas falls back because the existing left-arm/sleeve islands require the lower
half. Larger/arbitrary atlases are unsupported. Existing cubes retain 3/4-pixel
width, 12-pixel height, 4-pixel depth and the inflated conventional sleeve.
Left base/sleeve origins are (32,48)/(48,48); right are (40,16)/(40,32), in 64-unit
atlas coordinates. Base/sleeve materials and all TACZ animation matrices remain.

Default PNGs are read from the installed game's vanilla skin pack as before;
they are not distributed. Only TACZ-owned fallback textures are cached/unloaded.
If the installed fallback itself cannot load, defer arms instead of reusing any
old native texture. An unchanged fallback needs no repeated decode/upload.

## Lifecycle, diagnostics and thread boundary

World exit (including a world in which no gun was drawn), mod disable,
dimension change and the existing render resource/pipeline/pack generation
release path clear source thread/diagnostic state. Existing arm GPU resources
are released through their original owner. No skin query runs from menu events
or a polling worker. Runtime player/account/skin changes cannot reuse a previous
native result because native results are local to each draw.

`/taczskin diag 16` arms at most 16 decision changes for 30 seconds; counts 1..64
are accepted and `0` stops. Log source default/native, slim/wide, dimensions and
fallback reason. Stable decisions do not repeat merely because an unrelated
observer update increments the revision. Lifecycle clear cancels diagnostics;
re-arm after a world/backend/dimension transition. GPU/performance messages that
predate this feature retain their existing one-time/bounded behavior.

The existing `updateSkin` observer increments atomic revision/in-progress
markers only; it retains no menu skin, texture snapshot or image pixels, and
holds no TACZ lock across native engine work. Those atomics detect observed
updates; **they are not a lock or proof of synchronization for every registry,
geometry or texture mutation**. ThreadOwner checks are likewise prerequisites,
not a locking contract. This implementation follows the requested synchronous
owning render-phase policy; engine phase ownership and final texture publication
remain unproven by the static evidence. A successful build/unit test must not be
described as proof of those contracts. No new completion hook is assumed.

## Evidence and Java comparison

| Evidence | Established | Limit |
| --- | --- | --- |
| Windows `createOrUpdate` 0x14448DC70; Education `sub_102180AD0`, helper 0x10218C5A0 | ClientSkin storage hash 0x83B213AB; exact serialized full-ID byte match, reuse/refcount | Education is 1.26.33 Mach-O; addresses never port to Windows |
| Windows `_updateClientSkin` 0x14448A6B0, `updateSkin` 0x141404DC0; active client headers | Typed ClientSkin/info/color-owner chain, 0x160 entry cross-check | Windows/header evidence only for these lifecycle details |
| Historical 0.3.13 runtime report | 7 expired weak snapshots, 8 empty/unverified mesh-name rejections, 0 native binds | Old implementation; no 0.4.20 runtime acceptance |
| Existing Java `RenderHelper.renderFirstPersonArm`, PlayerModelMixin and functional hand renderers | Vanilla PlayerRenderer arm+sleeve delegation under TACZ gun transforms | No blanket custom 3D layer compatibility claim |

All addresses above are research citations only; implementation uses typed APIs.
No IDA session was opened, saved or closed while finishing this implementation.

The user-approved Option A is the divergence from Java: existing classic cubes
sample the engine's current color atlas instead of invoking vanilla PlayerRenderer.
Persona, custom 3D layers, animated pieces, cape/armor visibility and native-arm
experiments are excluded. Conservative rejection uses the approved default policy;
it does not attempt to reproduce unknown native conflict or subclient semantics.

## Validation and live checklist

Synthetic policy tests cover shared ownership/full-ID agreement, every readiness
gate independently, slim/wide conflicts/invalid enums, 64/128 normalized layout,
legacy/unsupported rejection, A -> B -> A, pending transitions and withdrawn
resources. Existing synthetic arm tests cover UV islands, sleeve inflation and
gun transform preservation. All 432 tests / 1,244,510 assertions pass (including
five new synthetic skin-policy cases). The existing full suite uses an ignored
local copy of the authorized read-only Java reference resources; new skin tests
use synthetic data only. No game launch or runtime acceptance was performed.
Server and client x64 Release builds both pass. Client configuration is left
active. Release metadata is synchronized at 0.4.20; changed working files retain
CRLF line endings and documentation is UTF-8 without BOM.

- [ ] Enter a world with a skin still loading: default arms, never another user's.
- [ ] Own classic wide and slim skins, left/right base and transparent sleeves;
  repeat with 64 and 128 atlases. Diagnostics must show native for supported skins.
- [ ] Change skin A -> B -> A while holding a gun; default during unresolved
  frames, then current skin; no previous skin flash. Repeat across accounts.
- [ ] Unsupported Persona/custom/animated/legacy skin: immediate Steve/Alex.
- [ ] Exit/rejoin, another world, dimension change and resource/backend reload:
  no stale texture, crash, menu query, or retained diagnostic budget.
- [ ] Normal/deferred/RTX: base and sleeve transparency, lighting, ADS, reload,
  inspect, shooting and both arm/gun animation match the preceding release.
- [ ] Stable selection produces one state log; readiness regression selects
  default immediately; `diag 0` and 30-second/64-change bounds stop output.
