# LeviLamina Mod Template

> [!WARNING]
> Remember to change the [LICENSE](LICENSE) file when you use this template

Mod Template for LeviLamina

## Usage

For detailed instructions, see the [LeviLamina Documentation](https://docs.levimc.org/LeviLamina/developer_guides/tutorials/create_your_first_mod/)

1. Generate a new repository from this template
2. Clone the new repository
3. Change the mod name and the expected LeviLamina version in `xmake.lua`
4. Add your code.
5. Run `xmake f -y -p windows -a x64 -m release` in the root of the repository
6. Run `xmake` to build the mod.

After a successful build, you will find mod in `bin/`

The current 0.4.150 compatibility branch targets LeviLamina **26.60.9** /
Minecraft **1.26.60**. Melee M1 data/rules and M2 per-pellet `calcSpread` are implemented;
V-key stock bash now uses authoritative server preparation, damage and cooldown;
in-game acceptance is pending. Configure `meleeKey` (default `V`, or `Disabled`) in
`mods/tacz/config/aim.json`. See [the M3 report](docs/MELEE-STOCK-0.4.57.md).
Both client and server install under `mods/tacz/`.
Both Release variants link; server temporarily identifies target blocks by ID
until LL fixes its vftable export. The upgrade is not released or runtime-validated;
see [the port report](docs/PORT-26.60.md) before packaging or deployment.

Active ammo unload is connected with **Alt+R** (both Alt keys); ordinary R still
reloads. Change `unloadKey` in `mods/tacz/config/aim.json` and restart/re-enable.
Server inventory revisions authorize each request, and matched results control
the local unload sound. Unload refusals now appear above the hotbar (action bar),
with chat as a fallback when GUI data is unavailable. In-game acceptance remains pending; see
[the unload entry report](docs/UNLOAD-ENTRY-0.4.50.md).

Gun-body `recoil_push` writes server motion and explicitly sends vanilla owner motion;
in-game acceptance is pending. `/tacz rdebug recoilmotionpacket 0` restores the old path.
See [the motion packet report](docs/RECOIL-MOTION-PACKET-0.4.49.md) for diagnostics and acceptance.

## Contributing

Ask questions by creating an issue.

PRs accepted.

## License

CC0-1.0 © LeviMC(LiteLDev)
