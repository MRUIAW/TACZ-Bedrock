# TaCZ-Bedrock

Timeless and Classics Guns Zero ([TaCZ](https://github.com/MCModderAnchor/TACZ)) ported to Minecraft Bedrock Edition **1.26.60** on [LeviLamina](https://github.com/LiteLDev/LeviLamina) **26.60.9** (native C++ client & server mods).

> Reference behavior contract: `_reference/TACZ-1.2.0` (Minecraft Java 1.20.1 Forge), preserving backward compatibility with 1.1.8 gun packs.

## Features

- Data-driven gun packs (`mods/tacz/gunpacks/`, ZIP or folder) with guns, attachments, ammo, recipes, and 20 built-in languages.
- First-person & third-person 3D models, skeletal Bedrock animations, optics/scopes, laser beams, shell ejection, muzzle flash & smoke, and LabPBR / Deferred / RTX support.
- Server-authoritative ballistics, penetration, damage falloff, hitbox debugging, recoil, heat, fire modes, melee, ammo boxes, gun smith tables, pegboards, gun display cases, ammo storages, targets, statues, and target minecarts.
- 3D world-positioned gunfire audio (`SoundSystemBase`) and multiplayer third-person sound & state synchronization.

## Building

Requires Windows x64, `xmake`, `clang-cl` (LLVM), and LeviLamina 26.60.9 packages:

```powershell
# Unit tests (no Minecraft/LeviLamina required)
xmake f -y -p windows -a x64 -m release --target_type=server
xmake build tacz-tests
xmake run tacz-tests

# Server release mod
xmake f -y -p windows -a x64 -m release --target_type=server
xmake build tacz

# Client release mod
xmake f -y -p windows -a x64 -m release --target_type=client
xmake build tacz
```

Outputs are written under `bin/tacz/`, including `tacz.dll`, `manifest.json`, and `behavior_packs/` / `resource_packs/`.

## Installation

Install the built client or server mod folder into `mods/tacz/` on LeviLamina **26.60.9** (Minecraft **1.26.60**). Both client and server variants include `behavior_packs/` and `resource_packs/` directly under `mods/tacz/`.

## Documentation

- [移植路线图 / Roadmap](docs/ROADMAP.md)
- [Changelog](CHANGELOG.md)
- [开发规范与约束 / Dev Rules](docs/HANDOFF-DEV-RULES.md)
- [交接状态与计划 / Status & Plan](docs/HANDOFF-STATUS-AND-PLAN.md)
- [移植适配说明 / Port 26.60](docs/PORT-26.60.md)

## License

See [LICENSE](LICENSE).
