Garage Lens 0.6.2 beta
Vehicle previews for Scooter Bros in GTA VI

Windows 10 or 11 x64, .NET Framework 4.8 for setup. Single player only.
Game profile 1.0.2.1 with VISE 0.5.0 or newer, Luau and the HUD enabled.
CNF 2.0 build ee424ca0e9 with VISE 1.2.6 passed installation and offline checks.
Live Scooter Bros previews on CNF still need confirmation.
Garage Lens 0.6.1 on Tequila Native with VISE 1.2.0 loaded 12 entries in-game and drew three
verified previews. The full automated route did not finish. The Classic
and Native images passed offline checks. See the guide for other builds.
https://github.com/GreyTheImp/Garage-Lens/blob/v0.6.2/docs/runners.md
Garage Lens 0.5.2 was tested in-game on LarpSandwich 0.1.6-beta with VISE 0.9.0.
Garage Lens 0.5.1 was tested in-game on VODKA 0.7.6 with VISE 0.6.2.
The mod checks the game image and handlers.

Windows setup
1. Close the game. Run Garage-Lens-Setup.exe.
2. Select a detected port or drop its folder or launcher onto setup.
   For CNF 2.0 on Windows, select bin\cnf.exe. Use bin for a manual install.
   Keep your current VISE host if it is up to date.
   For Tequila Classic, select the main folder. If Native has its own
   VISE, select native beside the main executable and update it separately.
   If Native shares the main VISE host, install once in the main folder.
   Use the root printed at the start of the current vise.log.
   Setup recognizes the vise and script-host subfolders of integrated
   hosts. Use your port to enable Luau and manage those hosts.
   If multiple runtimes appear, choose the one used by your launcher.
   KXR can use either bin or bin\OptiScalerRuntime. Only the selected
   folder is changed. Use Browse to select the runtime .exe directly.
3. Choose Install VISE or Check VISE updates. Confirm the version and folder.
   Setup downloads the official stable Windows bundle, verifies SHA-256
   and checks compatibility. Upgrades preserve vise.ini and back up changes.
   For incompatible releases, setup may offer VISE 1.2.6 without downgrading.
   Use the official VISE installer for partial or modified installations.
4. Choose Install Garage Lens or Update / repair. Launch the game, open
   Scooter Bros and highlight a car or bike. Ctrl+Shift+L toggles the HUD.
   Disabled files stay disabled. Enable GarageLens.asi and GarageLens.luau
   in your mod manager if needed. If the VISE canvas stops drawing on ABI
   1.11, the fallback uses a click-through window. Try borderless mode.

Detection finds Windows runtime folders. Each port still needs a working
Windows VISE host with Luau and HUD support. The ASI cannot run on native
Linux or macOS builds. Use the port's instructions for integrated hosts.

If setup fails
Download Garage-Lens-0.6.2-manual.zip from the release page below.
Install it manually or ask an AI assistant with local file access to
install it for you. Give it the manual ZIP and your runner folder.
Ask it to confirm the destination and follow the steps below.
https://github.com/GreyTheImp/Garage-Lens/releases/tag/v0.6.2

Manual installation
Install VISE with plugins\vise-luau.asi. The default configuration works.
If you disabled the HUD, set enable_overlay = true under [vise] in vise.ini.
Close the game and back up any previous mod.
Merge plugins and scripts from the ZIP into the active VISE root.
Keep your existing plugins\GarageLens\GarageLens.ini when upgrading.
Always replace the ASI and the Luau script together. The ZIP is complete.
Published releases: https://github.com/GreyTheImp/Garage-Lens/releases

To adjust the preview, edit LeftPercent, TopPercent and WidthPercent under
[Preview] in GarageLens.ini and restart the game. Setup keeps your INI and
backs up replaced files in GarageLens-Backups. Uninstall removes matching
files and leaves VISE and settings in place. To roll back, close the game
and restore the ASI and script from the same backup.

The optional Get_Images.exe in the manual ZIP downloads additional
reference images from the URLs in images.tsv and verifies their digests.
Run it beside images.tsv and copy the resulting plugins\GarageLens\images
folder into the corresponding folder in your installation. The 413 Studio
portraits work offline without this tool. Keep its cache out of shared ZIPs.
To compile the optional downloader, run source\build-images.cmd.

How matching works
At launch, the phone builds each row with a model and a localized title.
Garage Lens compares the title ID with that model. It keeps the rows in
order, including duplicates, and follows the phone's selection events.
Each opening starts a fresh list. It uses no OCR, inventory counts,
save files, row assignments or player-specific settings. Existing
StandoutChoices.txt and NativeVariants.txt files are ignored and left intact.

For example, an Elegy with title 0x95497580 selects the Venturas BLVD
portrait. Title 0x0BBA2261 selects the regular Elegy. Two copies can sit
next to each other. Both share kit 0x6E011784, which is never enough to
select the special portrait. When the phone provides only a regular or
unknown title, the mod keeps the base portrait. If a title is missing,
a unique row-specific preset or item ID can still identify the variant.
An unmapped model has no preview. Personal paint, upgrades and liveries
do not change the artwork.

Coverage
The Signature card displays 37 manufacturer emblems on 387 portraits.
Another 25 show the manufacturer as text. The Voyager trailer has no
confirmed make. Model years appear on 175 cards, including 102 that
inherit the year of the base model.

The complete installation uses 193 standard portraits and 220 special
portraits, including the existing Venturas. Open plugins\GarageLens\Standouts.html to browse
the special portraits, search by name or filter by evidence.

The local text database returned matching names for 216 title IDs. Live
testing covered one 12-row garage, including a Venturas and two regular
Emerus rows. The remaining special matches were simulated. A recognized
name does not establish that a car is obtainable in Scooter Bros.

Four portraits have recorded preset IDs but no independently verified title
in this build. They match only if a row supplies the exact derived title
and correct model, or the exact preset in the absence of a title.
* Snapmatic Penumbra FF
* Apollo Aggregates Rumpo
* CLB Promo Cheetah
* Dre'Quan's Widebody Dubsta

The 52 save matches in the gallery refer to published preset research.
The art catalog adds no vehicles. Generated studio art may differ from
the game's paint, geometry or details.

Technical notes
The ASI checks the game profile and handler signatures before installing
four observers using the VISE NearHook helper. The plugin observes three
vehicle queries and the phone's row insertion notification during launch.
It checks types and section sizes and copies the title ID immediately.
It never keeps a reference to a phone object. An incomplete title list
disables title matching for that opening. A broken model sequence disables
the preview. Other plugins changing these handlers can conflict.

Luau observes menu and focus events. If the first focus event is missing,
the first card can appear after 420 ms. A background worker prepares images
and caches up to 12 cards. The HUD position stays fixed. NativeDebug=1
in [Preview] in plugins\GarageLens\GarageLens.ini enables diagnostics.
Standouts=0 disables the 219 extra portraits. AutoVenturas=0 disables the
Venturas portrait. Restart after changing settings.

Automated checks
Run GarageLensCheck.exe "C:\Games\vodka" or pass another game directory.
The checker reads the installed artwork and simulates typed phone rows,
including standard and special cars sharing a model. It also tests invalid
data, missing titles, reordered rows and a 10,000-list replay. Exit code
zero means PASS. It never launches the game or modifies a save.

Optional live integration test for the 12-car reference garage
Load that save in free roam on foot with the phone closed and space to walk. Enable the HUD
and VISE Luau script watching. Leave controls idle. From this folder run
powershell.exe -NoProfile -File .\tests\Run-LiveTest.ps1 -GameDir "C:\Games\vodka"
For a separate Tequila Native host use -GameDir "C:\Games\Tequila\native".
If the runtime is elsewhere, pass its .exe path with -Runner.
For LarpSandwich use -GameDir "C:\Games\LarpSandwich\bin". Add -NoWalk
to skip the initial step when repeating the test.
Return to the game within six seconds. The test walks forward for 0.55 s,
opens the phone and retries the phone input once if needed. It then
confirms the known Scooter Bros tile once, scrolls down and back and exits. The test
never confirms a vehicle. It expects the same 12 vehicles in any order,
including the Venturas and two Emerus entries. Consecutive identical
portraits produce one logged HUD revision. Other garages may fail this test.
A stopped test may leave the phone open. The launcher removes its temporary
Luau file on exit. No test input runs during normal play.

The live check compares the selected IDs and successful HUD draw submissions,
reports the largest HUD callback interval in the first two seconds and flags
list captures over 100 ms. These are diagnostic timings, not GPU frame times.
To recheck a saved log use -ReplayLog "path\to\vise.log". Runs with complete labels but no
draw messages can be replayed as selection-only checks. Add -RequireDraw to
require the draw messages. Use the live script only with a loaded game.

Data and attribution
The vehicle catalog and collection names were cross-checked against
LeonidaPedia, GTA VI Explorer, the names collected by OnlyMoisties and
the Save Garage findings by HelloMoon-1 and contributors including DKSus17.
The original source material, saved games and reference photos are excluded.
https://www.leonidapedia.wiki/downloads/game-data
https://six.mics.dev/vehicle-mods
https://github.com/OnlyMoisties/gta6-native-db/blob/main/names/vehicle_presets.tsv
https://github.com/HelloMoon-1/save-garage/blob/main/docs/vehicle-variants-notes.md
https://github.com/HelloMoon-1/save-garage/blob/main/docs/standout.md

Build
Visual Studio 2022 x64 C++ Build Tools and the Windows SDK are required.
Run source\build.cmd to build the ASI and source\build.cmd test to build
the standalone checker in source. VISE helper code and headers are included.
See source\VISE-LICENSE.txt and LICENSE.txt.

SOURCES AND CREDITS
Neutral studio and 413 AI-generated portraits created for Garage Lens.
Manufacturer references from https://vice.city/makes/
Community badge models from https://402studio.dev/free
See plugins\GarageLens\NOTICE.txt for artwork sources and usage terms.
Additional visual references for selected vehicles, not bundled
https://gta-6-cars.wiki/gallery
https://gtawiki.app/vehicles/western-cliffhanger
https://gtasixhub.com/wiki/vehicles/bison-3800
Original references and fallback images downloaded by Get_Images.exe
Vehicle thumbnails rendered from the game's 3D models by GTA VI Explorer
(Mic Scripts). Visit https://six.mics.dev/vehicles and https://six.mics.dev/about
Venturas BLVD Elegy promotional photo by Rockstar Games via Leonida Hub
https://leonidahub.org/en/gallery/90-annis-venturas-blvd-elegy-gta-plus
Registration and delivery references for this release
https://gtadb.io/gta-6/vehicles/blast
https://gta6-japan.com/en/vehicles/mer-can-blast/
https://gta6-japan.com/en/vehicles/jobuilt-mb2-10/
https://gta6eggs.com/guides/cars-and-garages
Individual links and digests are in images.tsv.
Special vehicle names and corresponding models from GTA VI Explorer
https://six.mics.dev/vehicle-mods
VISE SDK, bridge declarations and vehicle identifiers by letilav0 and
contributors, MIT. https://github.com/letilav0/VISE/tree/v0.9.0
Reference screens for offline testing, not included
https://allthings.how/gta-6-scooter-bros-app/
Independent community project. GTA VI belongs to Rockstar Games.
No affiliation with Rockstar Games, Take-Two, VISE or Mic Scripts.
