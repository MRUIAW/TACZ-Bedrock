<p align="center">
  <img src="https://s2.loli.net/2024/04/30/NJrstR1QzpoLyIT.png" alt="Timeless and Classics Guns Zero">
</p>

<h1 align="center">TaCZ-Bedrock</h1>

<p align="center">
  <a href="https://github.com/MCModderAnchor/TACZ">Timeless and Classics Guns Zero</a> for Minecraft Bedrock Edition, ported to <a href="https://github.com/LiteLDev/LeviLamina">LeviLamina</a>.
</p>

<p align="center">
  <img src="https://img.shields.io/badge/Minecraft%20Bedrock-1.26.60-5B8731?logo=minecraft" alt="Minecraft Bedrock 1.26.60">
  <img src="https://img.shields.io/badge/LeviLamina-26.60.12%20%E2%80%93%2026.60.x-00B4A0" alt="LeviLamina 26.60.12 – 26.60.x">
  <img src="https://img.shields.io/badge/Ported%20from-TaCZ%201.2.0%20(Java%201.20.1)-E04E14" alt="Ported from TaCZ 1.2.0">
  <img src="https://img.shields.io/badge/status-beta-0EA5E9" alt="Status: beta">
  <img src="https://img.shields.io/badge/license-GPL--3.0-blue" alt="License GPL-3.0">
</p>

---

**TaCZ-Bedrock** is a native C++ port of [Timeless and Classics Guns Zero (TaCZ)](https://github.com/MCModderAnchor/TACZ) `1.2.0` for Minecraft Bedrock Edition **1.26.60**, running on [LeviLamina](https://github.com/LiteLDev/LeviLamina). It loads TaCZ Java gun packs **directly, without conversion**, and reproduces TaCZ's gameplay, rendering and data formats on both the client and the dedicated server.

> **In-game settings:** Press **`Alt+T`** in game to open the TaCZ configuration menu (keybind is customizable).

> **Status: beta.** The port is feature-complete and playable end to end, but a number of small visual and compatibility issues remain. Please report anything you find on the [issue tracker](../../issues).

## Features

- **Java gun packs, unconverted** — drop TaCZ gun packs (folder or `.zip`) into `mods/tacz/gunpacks/`. Guns, attachments, ammo, sounds, Lua scripts, animations, recipes and all 20 built-in languages are read from the original pack files.
- **First-person and third-person rendering** — Bedrock geometry and skeletal animations, optics with lens windows, laser beams, shell ejection, muzzle flash and smoke, LabPBR / Deferred / RTX support, and compatibility with the Arke shader loader.
- **Attachments and refit screen** — slot adapters, extended magazines, muzzle devices, optics and lasers with live colour editing, in a Java-style refit screen with property diagrams.
- **Server-authoritative ballistics** — penetration, damage falloff, headshots, hitbox debugging, recoil, heat, fire modes, charged and explosive ammo, melee and bayonets.
- **World content** — gun smith tables, ammo boxes, ammo storage, pegboards, gun display cases, targets and target minecarts, with a creative-inventory catalogue.
- **In-game settings** — a Lamium-style settings screen for the full TaCZ config, synced between client and server.
- **3D positional gunfire audio** and multiplayer third-person sound and state synchronisation.

## Requirements

| | |
| --- | --- |
| Minecraft Bedrock | **1.26.60** (client `1.26.60.05`, server `1.26.60.2` or later) |
| LeviLamina | **26.60.12** up to (not including) **26.61.0** |
| Platform | Windows x64 |
| Dependency | [UtilityRenderDistanceExpansion](https://github.com/MRUIAW/UtilityRenderDistanceExpansion) `>= 1.1.0` (installed automatically by `lip`) |

## Installation

Install with [lip](https://levimc.org/zh-Hans/lip/install.html). `lip` resolves LeviLamina and the required dependency automatically.

**Server (BDS):**

```sh
lip install github.com/MRUIAW/TACZ-Bedrock
```

**Client:** install the same package from LeviLauncher, or into your game instance:

```sh
lip install github.com/MRUIAW/TACZ-Bedrock
```

Both sides must run the same TaCZ-Bedrock version. A server without the mod will not let modded items work; a client without the mod cannot join a modded server and use the guns.

### Adding gun packs

The default TaCZ gun pack (`tacz_default_gun`) ships with the mod in `mods/tacz/gunpacks/`. To add more, drop TaCZ gun packs — a folder or a `.zip` — into that same `gunpacks/` folder on the **server** (and on the client too, if the pack ships client-side assets such as models or sounds). Run `/tacz reload` or restart to load them.

## Building

Requires Windows x64, [`xmake`](https://xmake.io), `clang-cl` (LLVM) and the LeviLamina 26.60.12 xmake packages.

```powershell
# Unit tests (no Minecraft / LeviLamina installation required)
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

The assembled mod is written to `bin/tacz/`: `tacz.dll`, `manifest.json`, the `behavior_packs/` and `resource_packs/` folders that LeviLamina loads automatically, and `gunpacks/` with the bundled default gun pack. Copy that folder to `mods/tacz/` to install it by hand.

## Versioning

Versions follow the ported TaCZ release. `1.2.0-beta.N` is the Nth test build of the TaCZ `1.2.0` port; `1.2.0` will be the stable release. Upstream TaCZ hotfixes to a release are folded into the same version line.

## Documentation

- [移植路线图 / Roadmap](docs/ROADMAP.md)
- [Changelog](CHANGELOG.md)
- [开发规范与约束 / Dev Rules](docs/HANDOFF-DEV-RULES.md)
- [交接状态与计划 / Status & Plan](docs/HANDOFF-STATUS-AND-PLAN.md)
- [实机部署与启停测试手册 / Deploy & Test](docs/HANDOFF-DEPLOY-AND-TEST.md)
- [移植适配说明 / Port 26.60](docs/PORT-26.60.md)

## Credits

- **Timeless and Classics Guns Zero** — [MCModderAnchor/TACZ](https://github.com/MCModderAnchor/TACZ). Programmers: `286799714`, `TartaricAcid`, `F1zeiL`, `xjqsh`, `ClumsyAlien`. Artists: `NekoCrane`, `Receke`, `Pos_2333`. This port would not exist without their work.
- **云梦**
- **LeviLamina dev** — mod loader, technical support, and API provision.

## License

- Code: [GNU GPL 3.0](LICENSE), the same as TaCZ.
- TaCZ names, gun pack designs and assets: © their respective authors, [CC BY-NC-ND 4.0](https://creativecommons.org/licenses/by-nc-nd/4.0/). The bundled default gun pack is redistributed under those terms; do not use it commercially.
