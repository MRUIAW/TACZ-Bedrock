# Third-Person Gun Pose 0.4.131

Gun displays select the arm pose through `third_person_animation`. The `default` pose uses TaCZ 1.2.0's `ThirdPersonManager.DEFAULT` pitch and yaw offsets, converted from radians to Bedrock Euler degrees. `hold` fixes those angles at zero ADS progress. Other non-empty names use the default pose. `empty` leaves the native pose in place and is the default for missing, null, or blank display values.

The local player blends between hold and aim in third person using the current gun's ADS snapshot. Remote players use the hold pose. The head bone supplies pitch and yaw in each hierarchy, with actor pitch and body-relative head yaw as a fallback. The vanilla `animation.humanoid.bow_and_arrow` uses negative X to raise both arms and opposite Y offsets to bring the arms inward. The vanilla `humanoid.custom.geo.json` parents each sleeve and held-item locator to its arm. Independently rigged sleeves receive the matching arm rotation directly.

## Hook Inventory

| Hook ID | Source | Native signature | SDK / MC | Export / priority | Symbol and install evidence | CPU phase, thread and gate | GPU path | Ownership and restoration | Live verification | Upgrade check | Fallback |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| `ThirdPersonPoseHook` | `src-client/client/render/ThirdPersonPose.cpp` | `void ActorSkeletalAnimationPlayer::$applyToPose(ApplyAnimationContext const&, RenderParams&, std::unordered_map<SkeletalHierarchyIndex, std::vector<BoneOrientation>>&, float)` | LL 26.60.9 / MC 1.26.60, `mc/world/actor/animation/ActorSkeletalAnimationPlayer.h` | `MCAPI`, `LL_TYPE_INSTANCE_HOOK`, Normal | Typed member pointer assertion and client `symbol_missing.json` (`missing=0`, `weak=0`). Installation reports `[3p-pose] ActorSkeletalAnimationPlayer::$applyToPose hook=true`. | Client skeletal animation evaluation after the native call. Requires an active world, an owning client, a player holding a registered TaCZ gun, and an enabled display pose. The local first-person view is excluded. Callback thread identity awaits live verification. | Existing actor rendering consumes the adjusted bone rotations. | Updates the caller's pose map in place, retains no native pointers, and unhooks on renderer disable. | Pending in Minecraft. Expect one `[3p-pose] applied` log per world token. `bones` counts directly updated bones. | Confirm the thunk ABI, `RenderParams::mActor`, `BoneTransformType::Rotation`, degree units, arm and sleeve names, and sleeve parent indices. | Native pose for inactive worlds, unowned clients, non-player actors, ordinary items, unresolved gun displays, `empty`, local first person, and hierarchies without matching bones. |

## Upgrade Checklist

| Check | Acceptance |
| --- | --- |
| ABI and imports | The typed signature assertion compiles on the Windows x64 release client. The generated symbol report shows `missing=0` and `weak=0`. |
| Hook lifecycle | Enable logs `hook=true` and disable logs `hook=false`. Each world session logs only its first pose application, including after leaving and rejoining. |
| Pose direction and ADS | In both local third-person views, check hold, partial ADS, and full ADS while turning and looking up and down. Check a remote player holding a gun at hold progress. |
| Skin and held item | Check classic and slim skins for sleeve alignment. Verify that the held gun follows `rightItem` and the left hand reaches toward the foregrip. |
| Native delegation | Check the local first-person view, an ordinary held item, and a gun whose display uses `empty`. Switch away from a gun and verify native arm motion resumes. |
