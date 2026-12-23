# Garage Lens Snapshots for Vodka

Version 0.7.0-vodka.1. A Windows x64 VISE plugin for title build 1.0.2.1, with automatic 528 × 312 vehicle snapshots in the Garage Lens HUD card. Vehicle identities and appearance fingerprints determine the cached preview. The Windows capture engine is adapted from ViceGaragePics and uses the game's hidden mirror camera. It does not switch the player's view or write to the story save.

Requires VISE 0.9.8 (Windows ABI 1.10), its Luau plugin, and enabled HUD overlay. Install VISE with the official installer for the actual Vodka runner folder. The package replaces the original Garage Lens ASI and script, and should not be installed alongside ViceGaragePics because both capture engines hook the same mirror functions.

## Validation status

The mod was cross-compiled for Windows x64, loaded by VISE 0.9.8 in an isolated Vodka run, and the Windows preview compositor passed offline tests. Live background capture in Vodka has yet to be verified.

## Build

Use Visual Studio 2022 C++ tools or an x64 Windows LLVM-MinGW toolchain. Configure a Windows x64 build and compile Release. `GarageLens.asi` is the output. For a manual package, place `GarageLens.asi` in `plugins/`, copy `GarageLens.ini` and the original Garage Lens art assets `badges.png` and `studio.png` from the official 0.6.0 manual release into `plugins/GarageLens/`, and copy `scripts/GarageLens.luau` into `scripts/`. The [installation instructions](INSTALL.txt) cover VISE setup and upgrading an existing installation.

## Attribution

- GreyTheImp and Garage Lens contributors, [Garage Lens](https://github.com/GreyTheImp/Garage-Lens), MIT.
- ViceGaragePics contributors, [ViceGaragePics](https://github.com/vicegarage/ViceGaragePics), MIT, commit `3946a3f70d1c25412ac5082c10a9f7aa1a0fe58c`.
- VISE contributors, [VISE](https://github.com/letilav0/VISE), MIT, Windows SDK 0.9.8.
- ViceHook contributors, [ViceHook](https://github.com/0x000NULL/vicehook), MIT and NativeDB CC BY 4.0 as described in the notices.

The `licenses/` directory retains the upstream licenses and artwork notices.
