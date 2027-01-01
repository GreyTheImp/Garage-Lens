# Garage Lens Snapshots

The default card uses Studio portraits and edition artwork. Set `AutomaticSnapshots=1` under `[Preview]` in `GarageLens.ini` and restart the game to opt into background photography. Missing keys default to off, including on upgrade. The standard card stays visible until a matching snapshot is ready.

With snapshots enabled, registered vehicles are identified by their individual inventory keys, with a fingerprint of their recorded appearance. The overlay displays a photograph of the corresponding recorded vehicle; the image cache is stored under the mod's persistent data directory. Photos are regenerated when the appearance fingerprint changes. Vehicle snapshots are captured at 528 × 312 pixels (50% more per dimension) for the 720 × 432 preview card. Existing 352 × 208 snapshots remain visible until the background capture refreshes them at the new resolution.

## Compatibility

- PengVIn 0.3.1 and 0.3.3, title build 1.0.2.1, VISE native host ABI 1.6 or later. Uses PengVIn's mod code and memory APIs and VISE's script bridge.
- Homestead garages using native registration can appear in the existing Scooter Bros list. Homestead-only parking assignments outside that list need separate support for Homestead's own UI.
- The snapshot cache is separate from story saves. Existing shared Vodka saves are read through the game's live inventory after the game loads them.
- Uses the existing Garage Lens toggle (Ctrl+Shift+L by default).

## Installation

Copy `target/release/libgarage_lens.so`, `mod.toml`, `GarageLens.ini` and `scripts/` into the PengVIn `mods/garage-lens/` directory. From [the upstream artwork directory](../../plugins/GarageLens), copy `portraits/`, `standouts/`, `badges.png`, `studio.png` and `NOTICE.txt` alongside the library. Enable VISE and Garage Lens. An INI in the persistent Garage Lens data folder takes precedence over the mod folder. The launcher portrait preference controls Studio artwork independently of background capture.

## Build

From `garage-lens/`, run `cargo build --release --locked` and `cargo test --release --locked`. The parent workspace contains the native SDK and VISE bridge. `tests/snapshot_selection.cpp` can also be compiled directly with a C++20 compiler.

## Credits

- [GreyTheImp/Garage-Lens](https://github.com/GreyTheImp/Garage-Lens), MIT; the native port is from [pengvin-community-mods](https://git.gtahub.st/pengvin-community/pengvin-community-mods) at commit `6745b8f88669e499cfe5cc87fc43cd4ce12a3f02`.
- [ViceGaragePics](https://github.com/vicegarage/ViceGaragePics), MIT, commit `3946a3f70d1c25412ac5082c10a9f7aa1a0fe58c`; the studio, appearance record parsing and snapshot image processing were adapted from its source.
- VISE and ViceHook contributors for the native ABI and native definitions. The upstream MIT notices are retained, and the PengVIn SDK/bridge have their own GPL licence.
