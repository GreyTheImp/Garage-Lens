# Garage Lens

**Vehicle previews for Scooter Bros in GTA VI** · Windows x64 · Game 1.0.2.1 · 0.6.2 beta

Highlight a car or bike in Scooter Bros to see its portrait beside the phone. The card stays fixed on the HUD as you move the camera.

**New in 0.6.2** · Setup recognizes CNF 2.0 on Windows and checks VISE 1.2.6. If the HUD loses its canvas, Garage Lens can restore the selected portrait without scrolling to another vehicle. [Find your build in the runner guide](docs/runners.md).

![Elegy Venturas BLVD highlighted in Scooter Bros with the 0.6.0 Signature card](docs/elegy-venturas-in-game.jpg)

*The gameplay images on this page use existing captures with the vehicle card rendered by Garage Lens 0.6.0.*

[Windows setup](https://github.com/GreyTheImp/Garage-Lens/releases/download/v0.6.2/Garage-Lens-Setup.exe) · [Manual ZIP](https://github.com/GreyTheImp/Garage-Lens/releases/download/v0.6.2/Garage-Lens-0.6.2-manual.zip) · [Release notes](https://github.com/GreyTheImp/Garage-Lens/releases/tag/v0.6.2)

## Install or update

1. Close the game and run **Garage-Lens-Setup.exe** on Windows 10 or 11 x64 with .NET Framework 4.8.
2. Select a detected runner, drop the port folder or its launcher onto the window, or use **Browse** to select the runtime executable. If several folders appear, choose the one your launcher uses. For CNF 2.0, select `bin/cnf.exe`. For Tequila, select the main folder for Classic or a shared VISE host. Select `native` if it has its own host. If you use both hosts, update each one.
3. Choose **Install VISE** for a new installation or **Check VISE updates** for an existing one. When a newer release is available, review the version and destination, then confirm **Update VISE**. You can keep a working version and install Garage Lens offline.
4. Choose **Install Garage Lens** for a new installation or **Update / repair** to upgrade. If you disabled Garage Lens in your mod manager, enable both the ASI and the Luau script. Open Scooter Bros in-game and highlight a vehicle.

![Installer with the VISE prerequisites present](docs/installer.png)

**If setup fails**, use the [manual ZIP](https://github.com/GreyTheImp/Garage-Lens/releases/download/v0.6.2/Garage-Lens-0.6.2-manual.zip) or ask an AI assistant with local file access to install it for you. The GitHub source archives require compilation.

1. Close the game. Check that the active Windows runner has VISE with Luau and the HUD enabled. Follow the port's instructions if it includes its own loader.
2. Back up your existing mod files and keep `plugins/GarageLens/GarageLens.ini`. Extract the manual ZIP and merge only `plugins` and `scripts` into the active VISE root from `vise.log`, preserving that INI. Update the ASI and Luau script together.
3. For AI-assisted installation, give the assistant the manual ZIP and your runner folder. Ask it to follow these steps, confirm the destination and verify both files before launching the game.

## How it works

The native reader follows the phone selection through VISE. It uses the model and title ID of each row, including duplicates, without taking screenshots or reading a save. Legacy aliases and scan intervals are ignored.

![Baller ST-D highlighted in Scooter Bros with its matching 0.6.0 preview](docs/larpsandwich-baller-st-d.jpg)

- **413 Studio portraits** include 193 standard models and 220 named editions. When only the model is known, its standard portrait stays visible. Unknown models without artwork have no preview.
- **Offline gallery** · Open `plugins/GarageLens/Standouts.html` in your installation. The gallery includes 37 motorcycle editions. Availability varies by game build.
- **Controls** · Press **Ctrl + Shift + L** to toggle previews. Set `LeftPercent`, `TopPercent` and `WidthPercent` under `[Preview]` in `plugins/GarageLens/GarageLens.ini` and restart to reposition the card.
- **Artwork** · The portraits are AI-generated from references. They don’t capture personal modifications or take photos of your own vehicle.

- **Manufacturer marks** · 387 cards use 37 emblems. The other 25 branded cards show the manufacturer in text. The Voyager trailer has no confirmed make.
- **Model years** · 175 cards have years. Of these, 102 use the year of the base model. The remaining 238 cards omit the year.

![Six Signature cards rendered by the offline HUD test](docs/studio.png)

## Compatibility

**CNF 2.0 with [VISE 1.2.6](https://github.com/letilav0/VISE/releases/tag/v1.2.6)** · Verified the installation on CNF build `ee424ca0e9` for Windows and checked the game profile, SDK interfaces, Luau script and HUD offline. The live phone view on CNF still needs confirmation. [CNF setup instructions](docs/runners.md#cnf-20-on-windows).

**Tequila Native with [VISE 1.2.0](https://github.com/letilav0/VISE/releases/tag/v1.2.0)** · Garage Lens 0.6.1 loaded in-game on ABI 1.11. The reader identified 12 vehicles and the HUD drew the Emerus, Baller ST-D and Elegy Venturas BLVD. The automated run stopped before the full route finished. Classic and Native both passed the offline image and handler checks.

**Offline tests** · Verified the VISE 1.2.6 SDK, profile, HUD interface and Luau host. Tested 230,000 simulated selections, the HUD at 1080p, 1440p, 2160p and 3440 × 1440, and the fallback display when the host stops drawing the card. Setup passed 687 checks across 109 folder layouts.

**Garage Lens 0.5.2 on LarpSandwich 0.1.6-beta with VISE 0.9.0** passed two in-game runs with DLSS Frame Generation set to 3×. Each run verified all 23 selections in a 12-vehicle garage and 21 HUD updates. The two adjacent Emerus entries use the same portrait in both directions.

The previous 0.5.2 build passed offline SDK and Luau tests on VISE 0.5.2, 0.6.0, 0.6.2, 0.7.0, 0.7.1, 0.8.0 and 0.9.0. Garage Lens 0.5.1 previously passed the in-game test on VODKA 0.7.6 with VISE 0.6.2.

### Windows ports and native builds

See the [runner guide](docs/runners.md) for Tequila and all 57 listings from [PortRadar](https://portradar.net/) on 29 December 2026. Setup can find runtime folders across Games libraries and supported launcher paths. A detected folder alone does not confirm gameplay compatibility.

- Prepare the game with the port first. Select the generated runtime. Leave converters and shader tools alone.
- For a built-in VISE host under `vise` or `script-host`, setup checks the port's own files and uses its plugin and script folders. Manage that copy of VISE in the launcher.
- The mod requires a Windows x64 process with VISE, Luau, the HUD and game profile **1.0.2.1**. Native Linux, macOS and ARM64EC plugins are unavailable. Windows builds under Wine or Proton are untested.
- If the VISE canvas stops drawing on ABI 1.11, a click-through Windows overlay can display the same card while the game has focus. Use borderless or windowed mode for this fallback. It hides when the canvas resumes or the phone closes.

The plugin uses public HUD canvas functions when available and falls back to the earlier bridge on older hosts. It requires host ABI 1.5 or newer within ABI major 1, Luau and the HUD. A changed phone protocol or rendering behavior may still require a Garage Lens update.

The 12-row live test covered the Venturas BLVD and two standard Emerus entries. Other special editions were simulated. Of 220 special title IDs, 216 resolved to names in the game’s text database. [Four IDs remain experimental](README.txt). No vehicles are added or unlocked.

<details>
<summary>VISE installation and recovery</summary>

![Setup offering VISE on a clean installation](docs/vise.png)

Setup checks the [latest stable VISE release](https://github.com/letilav0/VISE/releases/latest). After confirmation it verifies the Windows x64 bundle against the size and SHA-256 published by GitHub. It checks the bundle format, profile, and five native names, hashes and addresses. For new releases it also verifies the matching SDK archive and compares the host and HUD declarations with the embedded header. Setup reads the header without executing the SDK.

A clean install adds the core, XInput proxy, Luau, profiles, licenses, metadata and default configuration. Updates download the old release too, verify the files being replaced and refresh existing supported VISE plugins. Setup preserves `vise.ini`, custom mods and disabled plugins. If you disabled the overlay, set `enable_overlay = true` under `[vise]` and click **Refresh**.

If the latest release fails the profile or SDK compatibility checks, setup can offer the offline-tested 1.2.6 bundle with confirmation. It never downgrades VISE. A failed integrity check stops installation. Use the official installer for partial, modified or unrecognized installations. Avoid installing a second host on top of an integrated loader.

**Uninstall** removes matching mod files and keeps changed files, settings and VISE. Replaced files are backed up in `GarageLens-Backups`. To revert, close the game and restore the ASI and script from the same earlier version. Check dependencies before removing VISE separately. The files installed by the optional VISE step are listed in [Vise.cs](installer/Vise.cs).

</details>

## Build and test

Use Visual Studio 2022 Build Tools with x64 C++20, the Windows SDK and .NET Framework 4.8. From PowerShell in the repository root, run

```powershell
.\source\build.cmd
.\source\build.cmd test
.\source\GarageLensCheck.exe .
.\source\build.cmd hud
.\build\HudCheck.exe
.\installer\build.ps1 -Test
```

The last command builds `build\Garage-Lens-Setup.exe` and tests setup in isolated folders. Integration tests download the latest Windows bundle, its SDK and the 0.5.0, 0.9.1, 0.9.7, 1.1.0 and 1.2.0 bundles for upgrade tests. Omit `-Test` to build offline. [README.txt](README.txt) covers the optional image utility, in-game reference test and credits.

Optionally run `build\HudCheck.exe <original-game.exe> <native-game.exe>` locally to verify both sets of handler signatures. The checker maps each image read-only with execution disabled. Never include game files in a report.

For VISE compatibility checks, extract the Windows bundle and matching developer SDK. Pass the directories containing `vise-bundle.json` and `bin` to `tests\Check-Vise.ps1 -Bundle <bundle> -Sdk <sdk>`. This checks the game profile, native names, host API and HUD API, then runs the Luau test with the official offline test host.

## Credits

The badges use 36 community models from [402 Studio](https://402studio.dev/free) and a compact Gallivanter mark based on our [phone reference](docs/larpsandwich-baller-st-d.jpg). Manufacturer assignments were checked against [vice.city](https://vice.city/makes/). See the [artwork notices and source list](plugins/GarageLens/NOTICE.txt).

Thanks to [VISE](https://github.com/letilav0/VISE/tree/v0.9.0) for the SDK, [GTA VI Explorer](https://six.mics.dev/vehicles) and [Leonida Hub](https://leonidahub.org/en/gallery/90-annis-venturas-blvd-elegy-gta-plus) for vehicle references, and the contributors to [Save Garage](https://github.com/HelloMoon-1/save-garage) for variant research.

Independent community project. GTA VI and its trademarks belong to their respective owners. No affiliation with Rockstar Games or Take-Two. See the [code license](LICENSE.txt) and [VISE license](source/VISE-LICENSE.txt). Third-party pictures are excluded from the code license.
