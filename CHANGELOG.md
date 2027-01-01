# Changelog

## 0.6.2 beta · 1 January 2027

- Setup recognizes `bin/cnf.exe` in CNF 2.0, including when you drop the package folder or `cnf-mods.exe` onto setup. It identifies disabled Luau installations and preserves disabled Garage Lens components.
- Updated the verified VISE fallback to 1.2.6. Setup can refresh the official table merge library when already installed. Tested upgrades from 0.5.0, 0.9.1, 0.9.7, 1.1.0 and 1.2.0.
- The HUD can rebuild a canvas after persistent upload or draw failures without changing the selected vehicle. The card beside the phone remains the default. All 413 Studio portraits are included.
- Verified installation, the 1.0.2.1 profile, the Luau script and offline HUD behavior with the CNF 2.0 layout and Windows VISE 1.2.6. Live Scooter Bros previews on CNF still need confirmation.

## 0.6.1 beta · 29 December 2026

- Fixed previews failing to start on Tequila Native and other Windows conversions with larger game images. The reader still checks VISE's 1.0.2.1 profile, timestamp, native IDs and four handler signatures.
- Added a click-through fallback for the Signature card if the VISE 1.11 HUD canvas stops drawing. It follows the game window and hides when the phone closes or the game loses focus.
- Setup distinguishes Tequila Classic and Native, handles shared and integrated VISE hosts, and updates disabled components in place. Added support for more launcher and native folders. See the [runner guide](docs/runners.md) for the PortRadar list and platform limits.
- Updated the tested VISE bundle to 1.2.0. Verified upgrades from 0.5.0, 0.9.1, 0.9.7 and 1.1.0, along with backup, rollback and removal.
- Tequila Native with VISE 1.2.0 identified 12 entries in-game and drew the Emerus, Baller ST-D and Elegy Venturas BLVD. The full automated route remains unverified. Both Tequila image types passed offline signature checks.

## 0.6.0 beta · 22 December 2026

- Refreshed all 193 standard portraits and 220 special editions with a neutral studio backdrop, softer lighting and a matte floor.
- Added the Signature HUD with 37 manufacturer emblems across 387 previews. Another 25 cards show manufacturer names without an emblem. The Voyager trailer keeps its model name only.
- Added model years on 175 cards, including 102 inherited from the base vehicle. Corrected the manufacturer labels on the Sludge Wraith Injection and Axanthic Transgressor.
- Updated the offline gallery and Windows setup. Setup checks the latest stable VISE and can offer the tested 0.9.7 Windows bundle if a future version fails compatibility checks.
- Featured the Pegassi Vitello in setup. Expanded Windows port discovery to cover more launcher libraries, custom paths and nested runtimes, including KXR, Darp, GhostX and sludgemu. Packages with several runtimes now prompt you to choose the active folder.
- Added offline HUD rendering tests at four resolutions. Verified simulated selection, the 0.9.7 SDK and Luau host, clean installation and VISE upgrades from 0.5.0 and 0.9.1. In-game verification is pending.
- If setup fails, install the manual ZIP yourself or ask an AI assistant with local file access to install it for you. Keep your existing `GarageLens.ini` and update both `plugins` and `scripts`.

## 0.5.2 beta · 19 December 2026

- Setup checks the latest stable Windows release of VISE and offers installation or an upgrade with confirmation. It verifies release files, preserves settings, backs up replacements and rolls back failed writes.
- Setup checks the game profile, native map and SDK interfaces. If a compatibility check fails, it can offer the offline-tested 0.9.0 release without downgrading VISE.
- Garage Lens uses the public VISE HUD canvas API when available and retains support for the earlier bridge.
- Added Windows runner layouts and fork names. LarpSandwich now targets `bin\larp.exe` when the launcher or package folder is selected.
- Offline installation tests covered upgrades from 13 official releases between 0.2.0 and 0.8.0 to 0.9.0.
- Verified 46 selections across two in-game runs on LarpSandwich 0.1.6-beta with VISE 0.9.0. The live test now accepts the same 12 vehicles in any order and accounts for adjacent rows sharing a portrait.

## 0.5.1 beta · 16 December 2026

### VISE 0.6.2 compatibility

- Fixed setup rejecting VISE 0.6.0 and 0.6.2. Setup now shows the version from the bundle manifest and still accepts 0.5.x for game profile 1.0.2.1.
- The stock VISE configuration works without editing `vise.ini`. Setup still warns when the overlay is explicitly disabled.
- On a clean installation, **Install VISE** offers the official 0.6.2 Windows bundle and verifies its size and SHA-256. Existing VISE files stay in place.
- Garage Lens checks the HUD drawing functions before starting the vehicle reader and logs missing Luau features.
- Added tests for the VISE host API, phone script and installer. The 413 portraits and automatic matching rules are unchanged.

Close the game and choose **Update / repair**. To upgrade VISE itself, use its [official installer](https://github.com/letilav0/VISE/releases/tag/v0.6.2).

## 0.5.0 beta · 14 December 2026

### Automatic previews in Scooter Bros

- Garage Lens now reads the selected row, vehicle model and title ID from the phone through VISE. It no longer captures the screen or requires Windows OCR.
- Named editions that share a model can have different portraits. The regular Elegy and the Elegy Venturas BLVD are a good example. If the phone only identifies the base car, Garage Lens keeps its standard portrait.
- The list refreshes each time you open the app. Duplicate models keep their positions. You don’t need to assign pictures, create aliases or share a save file.
- Added 219 portraits, bringing the total to **413** across 193 standard models and 220 named editions. Open `plugins/GarageLens/Standouts.html` to browse the special editions offline.
- The plugin prepares images on a background thread and caches up to 12 cards. The preview stays fixed on the HUD while you move the camera.

### Updating from 0.4.1

Close the game, run **Garage-Lens-Setup.exe**, select your existing installation and click **Update / repair**. Setup keeps your INI file and backs up replaced files. Old OCR aliases and scan timing settings are ignored. New installations can use **Install VISE** if prompted. The manual ZIP includes the full mod.

### Compatibility and coverage

Tested on Windows x64 with VODKA, game profile **1.0.2.1**, VISE **0.5.0**, Luau and the overlay enabled. Other runners are unverified. The native plugin checks the game image and its handlers before enabling previews.

Two in-game passes through a 12-vehicle garage produced 46 matching HUD submissions, including the Venturas BLVD. The other special editions were tested with simulated rows. The game’s text database confirmed 216 special title IDs. Four remain experimental. Studio portraits are AI-generated and may differ from personal paint, wheels and upgrades.

## 0.4.1 beta · 13 December 2026

Added Windows setup with optional VISE installation, a fixed HUD and 194 Studio portraits. This version used local Windows OCR.
