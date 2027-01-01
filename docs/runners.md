# Runner guide for Garage Lens 0.6.2

**Use the VISE root that serves your current game session.** Open the newest `vise.log`, check the first line for the root, and look for the matched target `1.0.2.1`. Close the game before changing files. Setup selects one runtime at a time. The manual ZIP goes into that VISE root, with `plugins` and `scripts` side by side.

## CNF 2.0 on Windows

1. Close the game and the mod manager. Select the CNF folder in setup, drop `cnf-mods.exe` onto it, or browse to `bin/cnf.exe`. Check that the selected folder ends in `bin`.
2. If `bin/vise.log` already reports VISE 1.2.6, keep that installation. Enable `vise-luau.asi` in your manager if necessary. Choose **Update / repair** or **Install Garage Lens**.
3. For a manual update, merge `plugins` and `scripts` into `bin`. Keep `plugins/GarageLens/GarageLens.ini`. Leave the CNF loader, the separate `mods` folder and the game data alone.
4. Enable both Garage Lens components in your manager. Open Scooter Bros in story mode, highlight a vehicle and check the card beside the phone. Look for `Garage Lens 0.6.2 loaded` and `Garage Lens: native phone reader ready` in the same session.

The installation and offline checks covered CNF 2.0 build `ee424ca0e9`, cnf-loader 0.3.6 and VISE 1.2.6. An in-game check of the phone on this build is still pending.

## Tequila

| Mode | Where to install |
| --- | --- |
| [Classic](https://github.com/recompdev/tequila) | The main folder beside `tequila.exe`. |
| [Native](https://github.com/recompdev/tequila/blob/main/docs/native-version.md) with its own VISE | Prepare the game first. Select `native/tequila.exe`. The file named `tequila-native.exe` is the builder. |
| [Native using the main VISE host](https://github.com/recompdev/tequila/blob/main/native/crates/tequila-pc/src/mods.rs) | Install once in the main folder. Confirm the root in the log before adding a second copy. |

If each mode has its own VISE host, update both. If your manager disabled Garage Lens, enable both `GarageLens.asi` and `GarageLens.luau` after updating. Setup preserves disabled files. Look for `Garage Lens 0.6.2 loaded` and `Garage Lens: native phone reader ready` in the same session.

**In-game check** · Tequila Native on Windows with VISE 1.2.0 loaded the reader and the Luau script. The log recorded 12 entries and HUD submissions for the Emerus, Baller ST-D and Elegy Venturas BLVD. The automated 23-selection route stopped early when focus changed. Classic was checked offline using the original game image.

## PortRadar

The [tracker](https://portradar.net/) listed 43 Windows, 8 Linux and 6 macOS entries on 29 December 2026. Each link below points to the listed project. These are installation notes. No other port has a full in-game result for this release.

Windows x64 VISE needs Luau, the phone API, the HUD and the Xbox 1.0.2.1 profile. A launcher can offer a native Windows conversion, a different renderer or a native Linux executable. The label alone cannot establish compatibility. The [VISE scanner](https://github.com/letilav0/VISE/blob/v1.2.0/core/src/process_scanner.cpp) can recognize larger Windows images. Garage Lens still verifies all four handlers.

For a port-managed host, enable Luau in that port. If setup reports a missing component or more than one host, check which folder the launcher actually uses. Keep one host per process. Never put Garage Lens into the raw game archive folder.

For Wine or Proton, use the [Windows bundle](https://github.com/letilav0/VISE/releases/tag/v1.2.0) only if the port supports it and use the manual ZIP. These paths are untested. The [native Linux host](https://github.com/letilav0/VISE/blob/v1.2.0/adapters/linux_preload/linux_core_preload.cpp) loads shared objects and lacks the Windows overlay. Garage Lens does not ship an ELF, Mach-O or ARM64EC plugin.

### Windows

| Project | Installation notes |
| --- | --- |
| [larp](https://fluxer.com/channels/1574511353316511744/1578858650338861061) | Select the folder containing `larp.exe` after preparation. The tracker links to a community channel. |
| [Larp (NO RTX)](https://github.com/gleb4456/LARP-no-rtx-fix/) | Vega uses `Vega/Stable/vodka-sync56v10.exe` or `vodka-inair56.exe`. GTX uses `nomesh/vodka.exe`. |
| [VIBox](https://git.gtahub.st/VIBox/VIBox) | Use `bin/vibox.exe` or the standalone `vibox.exe`. |
| [larp-more-better](https://git.gtahub.st/larp-more-better/larp-more-better) | Finish Native Setup and select the generated `larp.exe` beside `larp_hal.dll`. Skip the converter and bakers. |
| [sludgemu](https://github.com/chvabalo-interactive/sludgemu) | Use the folder with `sludgemu-runtime.exe` or the CLI. Check whether VISE actually starts in the game process. |
| [Vodka Continued](https://git.gtahub.st/ClemEsBot1/vodka-continued) | Select `vodka-continued.exe`. On the [native beta](https://git.gtahub.st/ClemEsBot1/vodka-continued/releases/tag/vodka-continued-1.1.4-beta.2), enable mods and VISE in the launcher. Avoid temporary cache generations. |
| [Shiraz](https://github.com/2archiver/Shiraz) | Default uses `vodka.exe`. Native generates `native/shiraz-game.exe`. Skip both preparation programs. |
| [Visix](https://github.com/six6336/Visix) | Select `bin/larp.exe` or the prepared `VisixHustler/native/darner.exe`. |
| [doomsday](https://git.gtahub.st/doomsday-native/doomsday) | Locate the prepared `doomsday.exe`. Its custom runtime still needs a matching VISE image and phone support. |
| [JHX](https://github.com/JHXPRJCT/JHX) | Use `bin/JHX.exe`. |
| [Bloody](https://radicle.network/nodes/oak.radicle.garden/rad%3Az3bcbfcmASuq98ipHRT2ejohnGnyj) | The [native launcher source](https://git.gtahub.st/bloodyguy/bloody-native/src/branch/main/launcher/Settings.cs) generates `files/bin/bloody-game.exe`. Older forks may use `victory.exe`. |
| [bandaid](https://github.com/dasidk/bandaid/) | Use `bin/larp.exe`. |
| [Larp-Nerr](https://git.gtahub.st/Nerr/larp-nerr) | Look for `runtime/bin/larp.exe` or a renamed Larp-Nerr runtime. The Hustler development branch also builds a separate preparation tool. |
| [vespera](https://github.com/JonathanMXO/vespera) | Select `bin/vespera.exe` or `bin/larp.exe`. |
| [GimmzyLarp](https://git.gtahub.st/gimzzy/GimzzyLarp) | Locate the generated LARP runtime inside the selected version folder. |
| [VIking](https://git.gtahub.st/Viking/viking) | Look for `larp-viking*.exe` or `viking-engine.exe`. |
| [yotikz](https://github.com/Kosko4578/yotikz/) | Choose `bin/yotikz.exe`. The top-level file with the same name is the launcher. |
| [VCRR](https://github.com/sh4rron/vcrr) | Choose `bin/vcrr.exe`. |
| [Golden Hour](https://git.gtahub.st/SenorFinn/golden-hour/) | Select `bin/larp.exe`. Check `bin/script-host` on native releases and `bin/vise` on older releases. The integrated package must include Luau. |
| [larp-lite](https://git.gtahub.st/oplite/Larp-Lite/) | Select the prepared `bin/larp.exe`. |
| [J-Box](https://git.gtahub.st/JohnPort/J-BOX) | Classic uses `jbox.exe`. Native uses `native/jbox-native.exe` after setup. |
| [VIcious Cycle](https://github.com/BvtterFvcker/VIcious-Cycle) | Select `vicious.exe` under `build/diag`, `build/release` or `build/tracy`. |
| [Beer](https://git.gtahub.st/Beer-XOF/Beer) | Choose `bin/beer.exe`. Enable VISE under Mods. Local host detection verified with VISE 1.2.0. |
| [AyyLMAO](https://git.gtahub.st/skodar/AyyLMAO) | **Incompatible profile.** Its PS5 conversion does not provide the Xbox 1.0.2.1 profile used by this reader. |
| [LarpSandwich Native](https://git.gtahub.st/MochaMishu/LarpSandwich_Native/) | Prepare with `LarpSandwich.exe`, then select `bin/larp.exe`. |
| [shi8](https://git.gtahub.st/shi8/shi8) | Choose `engine/shi8-engine.exe` or `engine/native/shi8-game.exe`. `shi8-native.exe` prepares the game. |
| [Sunset](https://github.com/eKyNo-X/sunset) | Select `sunset.exe`. Its Vulkan renderer requires a working VISE phone and HUD path. |
| [Jaxe](https://git.gtahub.st/MrEikka/jaxe/) | Use `bin/jaxe.exe` with VISE enabled. |
| [SAS larp](https://git.gtahub.st/SASKOMANDO/SAS-Launcher) | Use `bin/larp.exe`. |
| [LARPSLOP](https://github.com/wizard369op/wizardslop/) | Use the directory containing `larp.exe` next to `larpslop.exe`. |
| [larp-amd](https://git.gtahub.st/iceboerg00/larp-amd) | Use `bin/larp.exe`. |
| [KXR](https://github.com/AGVibecoder/KXR) | Check `bin/vise` and `bin/OptiScalerRuntime/vise`. Some OptiScaler packages omit Luau. Use a working host with Luau. Setup leaves bundled hosts intact. |
| [Darp](https://git.gtahub.st/Dankster/Darp) | Choose `bin/darp-core.exe`. |
| [vodka-rdna](https://git.gtahub.st/VGLALALA/vodka-rdna) | Choose `vodka.exe` or `vodka-znver5.exe`. |
| [Sacirema](https://git.gtahub.st/Triple3J/Sacirema) | Use `bin/larp.exe`. |
| [Hustler AMD](https://git.gtahub.st/pyrodonkey/Hustler-AMD) | Use the generated `bin/larp.exe`. The `bin/hustler.exe` tool prepares the game. |
| [Hustler AMD Vice](https://git.gtahub.st/Macko/hustler-amd) | Look for the runtime in `amd`, including `amd/hustler.exe`. Check the VISE root after the launcher prepares the game. |
| [larpcity](https://git.larpcity.xyz/larpcity/larp) | Use `bin/larp.exe` or its active build under `target`. |
| [larp-frontier](https://git.gtahub.st/cuddlyblanket/larp-frontier/) | Use `bin/larp.exe` or `bin/larp-znver5.exe`. |
| [larp-battlemage](https://git.gtahub.st/BuxtonBolte/larp-battlemage) | Use `bin/larp.exe`. |
| [GhostX](https://git.gtahub.st/GhostX/GhostX) | Select `ghostx-engine.exe` in its runtime folder. |
| [Legend](https://github.com/fixafail/Legend) | Look for `Legend-FAC.exe` or `larp.exe`. |
| [CNF-Inevitable](https://git.gtahub.st/Thanontos/CNF-Inevitable-Build) | Locate the active `bin/larp.exe` or CNF runtime. |

### Linux

| Project | Installation notes |
| --- | --- |
| [PengVIn](https://radicle.network/nodes/iris.radicle.network/rad%3Az2K8fticzSEZb5PF9YDFk2GHY3V3b) | Use the manual ZIP only for the Windows runner with Windows VISE under Proton. The native ELF build cannot load this ASI. |
| [nativ64](https://git.gtahub.st/Panzanella/linux-native) | The Linux VISE fork uses Linux plugins. No native Garage Lens binary. |
| [VIBox](https://git.gtahub.st/VIBox/VIBox) | For the Proton runner, use Windows VISE next to `vibox.exe`. |
| [Warp](https://git.gtahub.st/Lumice/warp) | Check the generated `program` directory under `WARP_HOME` or `~/.local/share/warp-hustler`. Requires a Windows VISE host under Proton. |
| [Sunset](https://github.com/eKyNo-X/sunset) | Native Vulkan/Linux builds cannot load the Windows ASI. |
| [VIne-xmem](https://git.gtahub.st/Matimmio/VIne-xmem) | For Proton, check the active xmem runtime for Windows VISE. An ELF runtime needs a Linux plugin. |
| [freaky-larp](https://radicle.network/nodes/iris.radicle.network/rad%3AzfCC16ULoXf9UTDB7QqQah7fx6pu) | No verified Windows VISE path. The tracker links to Radicle. |
| [larc-linux](https://git.gtahub.st/Ritchietos/larc-linux) | Native Linux runtime. No Windows ASI support. |

### macOS

| Project | Installation notes |
| --- | --- |
| [vodka-macos](https://github.com/mathiash98/vodka-macos) | ARM64EC is outside this build. An x64 Wine installation would need Windows VISE. |
| [WinMac](https://github.com/sahib453/WinMac) | `winmac.exe` runs through CrossOver. Windows VISE and graphics support are unverified. |
| [larp-macos](https://github.com/zzoko/larp-macos) | `larp-mac.exe` runs through Wine. Windows VISE and graphics support are unverified. |
| [macbox-gdk (srt54558)](https://github.com/srt54558/macbox-gdk) | Only the x64 Wine `gdk-run.exe` is a possible host. ARM64EC is outside this build. |
| [macbox-gdk (Mel-Jecker)](https://github.com/Mel-Jecker/macbox-gdk) | Check the x64 Wine build only. No native Apple Silicon binary. |
| [candice](https://codeberg.org/nnmrts/candice) | No verified Windows VISE path for this macOS fork. |
