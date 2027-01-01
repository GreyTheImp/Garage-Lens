# Garage Lens for VODKA (Windows x64 preview)

Version 0.7.0-vodka.5 targets title build 1.0.2.1 and the VISE 0.9.8 Windows SDK (ABI 1.10). The standard card uses Studio portraits and edition artwork. Automatic snapshots are off on fresh installs and upgrades unless you explicitly set `AutomaticSnapshots=1` under `[Preview]` in `GarageLens.ini` and restart. The standard card remains available while a photo is pending.

With capture enabled, the hidden mirror camera photographs registered vehicles at 528 × 312. The cache uses inventory keys to distinguish identical models and appearance fingerprints to identify changes. Image processing and cache writes run on a worker thread.

## Build and install

Configure this directory with CMake and an x64 Windows toolchain, build Release and run CTest. Keep the parent repository's artwork available for the card test. Follow [INSTALL.txt](INSTALL.txt) to install the resulting `GarageLens.asi`, script, configuration and artwork.

## Preview checklist

The Windows ASI cross-compiles with LLVM-MinGW. The isolated loader test uses VODKA 0.7.0 under GE-Proton11-16 and the VISE 0.9.8 bundle (ABI 1.10). Native Windows gameplay still needs verification.

- Check default Studio cards and confirm no capture activity.
- Opt in and verify nonblank background photos without a visible camera switch.
- Compare two differently customized cars of the same model in Scooter Bros.
- Register a new car, change its appearance and check refresh and cache reuse after restarting.
- Check frame pacing while driving and while photos are being taken.

## Attribution

- GreyTheImp and Garage Lens contributors, [Garage Lens](https://github.com/GreyTheImp/Garage-Lens), MIT.
- ViceGaragePics contributors, [ViceGaragePics](https://github.com/vicegarage/ViceGaragePics), MIT, revisions `3946a3f`, `9c13093` and `73661af`.
- VISE contributors, [VISE](https://github.com/letilav0/VISE), MIT, Windows SDK 0.9.8.
- ViceHook contributors, [ViceHook](https://github.com/0x000NULL/vicehook), MIT and NativeDB CC BY 4.0 as described in the notices.

The `licenses/` directory retains the upstream licenses and artwork notices.
