# YSFLIGHT Vita Edition — bring-up laboratory

Experimental branch. Original simulator and runtime remain intact. No playable Vita build or performance claim yet.

## Implemented
- Native controller reader for the existing YsJoyReader API, using SceCtrl.
- Four analog axes, eight buttons and 8-way D-pad (POV); neutral state on failed reads.
- Existing calibration format, stored under ux0:data/YSFlightVita.
- CMake backend selection for Vita; independent ARM link probe.
- Linux baseline builds the original GL1 simulator against a pinned captainys/public revision.
- The link probe is explicitly NOT the game. No public release or game VPK is produced.

## Remaining integration gates
1. Port captainys/public: fssimplewindow, fslazywindow, GL headers/GLU, system fonts, ysport, yssocket and threading; choose vitaGL GL1 after checking required functions.
2. Add native src/platform/vita with FsPollJoystick, window lifecycle, persistent file paths and input mapping. The reader is not yet connected to the game platform.
3. Port sound and network (offline first); remove desktop plugin loading for Vita. Preserve original aircraft/scenery/physics.
4. Configure cross-build of the actual ysflight32_gl1 target, package the original runtime and license, then test menu and flight in Vita3K and on hardware.
5. Profile at 960x544, target 30 FPS minimum and 60 if feasible, stock clocks. Only then consider workload splitting and optional CapUnlocker.

No emulator or physical test has been performed. The SDK container is pinned to the digest from the successful controller link probe. Retain upstream copyright notices.

## B002
The B001 controller ARM link succeeded; the Linux GL1 build failed at fsfontrenderergl.cpp because the current public library exposes a legacy non-const pointer signature. Use its font-selection helper instead. Add a pinned vitaGL API inventory and an Xvfb command-line smoke test of the original Linux executable. These do not constitute a Vita run. GL bitmap/raster functions are not available directly in the pinned vitaGL header and require a real replacement, not no-op stubs.
