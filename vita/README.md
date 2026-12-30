# YSFlight Vita

## B034 — terrain and workload

Install `YSFlight Vita.vpk` (YSFL00034, version 00.34) alongside B033. Use explicit object-linear terrain coordinates, separate textured grid and wall draws, reuse map transforms across both passes, and cache bitmap glyph runs. Audio requests user core 1 and vitaGL cleanup uses user core 2. Clock settings remain unchanged. `WORK` in `ux0:data/YSFlightVita/native-b034.log` reports cumulative elapsed microseconds over 120 frames. Map and field times are part of draw time. See `audio-b034.log` for audio affinity. Physical validation pending.

## B033 — runway to flight

Separate title YSFL00033. The B032 log stopped after the first two worker batches at liftoff. On Vita, keep elevation, region, collision and particle calculations on the calling thread throughout flight. Original physics steps, graphics and controls retained. B033 completed takeoff and sustained flight on hardware. The tester reported visual artifacts and uneven performance.

## B032 — gun and impact rendering

Separate title YSFL00032. B031's relocated return address resolves to vglSwapBuffers after sceGxmDisplayQueueAddEntry. Both B030 and B031 logs stopped about 1.1 simulation seconds after the first R press. The specific GPU command remains unknown. Clear stale client pointers, draw impact meshes directly within a per-frame budget, and correct the water strip topology on the VBO path. No system dialog is active at swap.

In ux0:data/YSFlightVita/native-b032.log compare FX_SUBMIT and FX_COMPLETE for the first frame of each effect. Hex flags: 1 tracer, 2 flash, 4 fireball, 8 water, 10 particles. The first occurrence of each flag uses a post-swap GPU fence. Audio: audio-b032.log. Hardware test pending.

## B031 — full graphics, GPU stability test

Separate title YSFL00031. B030 stopped in vitaGL scene_reset via glFlush at 0x810bc8e2 in SimDrawAircraftInterior. This locates the CPU wait, not necessarily the offending GPU command. Remove redundant intermediate scene restarts, reserve more command space, draw packed particle batches, and release cloud buffers at reset/destruction. VBO counters measure live logical allocations, excluding driver overhead and deferred frees. Compare menu_entry after several flights in ux0:data/YSFlightVita/native-b031.log. Audio diagnostics: audio-b031.log. Hardware test pending.

## B030 — runway test

Separate title YSFL00030, shared configuration. Logs: ux0:data/YSFlightVita/native-b030.log and audio-b030.log. Full renderer, sequential ground queries and live throttle/brake sampling. Physical validation pending.

## B029 — original full scene

All flights use SimDrawAllScreen again. No marker file is needed. During manual ground roll, a held maximum throttle command is honored even across initialization. With the native hold-only brake scheme, power releases a residual brake unless the brake button is held. Ground particle sorting uses the original serial sorter. Hardware testing pending.

## B028 — historical physical PS Vita free-flight test

Default regular flight uses a coarse terrain mesh and runway regions, simplified instruments and the original flight simulation. Buildings, obstacles, effects and combat are not visualized in this test; collisions still apply. Use a runway start in clear weather. Create ux0:data/YSFlightVita/full-scene.txt before starting to restore the original rendering path. Remove it to return to simplified flight.

## B027 — physical PS Vita test build

Initialize pad 0 on first poll and retry failed initialization. Recover native controls in memory if the saved flight profile lacks stick roll/pitch or any usable Vita buttons. The first 24 flight button edges are reported as PAD_PRESS.

## B026 — physical PS Vita test build

Menu: left stick moves the yellow cursor, Cross clicks or drags, Circle sends Escape, Triangle Enter, Square Space, L/R Shift-Tab/Tab, D-pad arrow keys. Touch remains available. Flight assignments are separate. Check INPUT and CONTROL in native.log.

## B025 — physical PS Vita test build

Default launch goes straight to the menu, skipping the opening demo. One startup console frame, one shared font image, static menu background, no fixed 25 ms sleep on active menus. Wall-clock updates are capped at 50 ms, so flight can slow down below 20 FPS. Check INIT timestamps, BOOT_DIRECT_MENU, FIRST_DRAW_END and MENU_FRAME, then PACING during regular flight. No physical performance result yet.

## B024 — physical PS Vita test build

Same title ID as B023 (YSFL00001). Back up the previous installation and data before updating. Periodic samples skip explicit storage sync; the last samples can be lost on a crash. Startup and simulation markers still request sync.

Compare B023 and B024 on the same Vita, clocks, aircraft and scenery. Start cold, fly for five minutes, return to menu and repeat. Copy ux0:data/YSFlightVita/native.log before restarting. Run `python3 vita/pacing.py native.log` on B024. Compare steady flight separately from loading and suspend/resume. Each PACING window measures intervals between completed swaps; swap_max_us includes VSync. over100 is a subset of over50. Hardware results pending.

## B023 — physical PS Vita test build

The vita/bringup workflow packages YSFLIGHT-Vita-B023-internal.vpk and its SHA-256 checksum in YSFLIGHT-B023-PSVITA. Hardware testing is pending. Verify cold launch, menu touch, a flight, return to menu and a second flight. Check ux0:data/YSFlightVita/native.log and native-previous.log after a crash. Frame samples are five seconds apart and heartbeat and memory samples ten seconds apart. Compare performance on the same aircraft and scenery as B022.

## Historical bring-up notes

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

## B003
Native FsSimpleWindow backend source added (vitaGL 960x544 context, buffer swap, process timers, pad and touch events). CI compiles the translation unit against pinned headers. It is not yet wired into public CMake or linked with the actual simulator; native IME, audio, network and legacy GL raster APIs are still missing. No VPK is generated by this job.

## B004
B002 built the complete Linux GL1 executable successfully (100%). Its command-line help printed the version and parameters, but the job was marked failed because upstream intentionally exits 1 for -help. Validate both that exact exit code and output, not just exit status. B003 native Vita window translation unit compiled successfully. Neither result is an emulator or flight test.

## B005 — original ARM object integration
- Native game-platform bridge adapts the original FsPollJoystick path, preserving calibrated axes, buttons and POV, with successful polls returning YSOK. This is not yet linked into the executable.
- Seven scalar/vector fixed-function GL adapters; no fake implementations for rasterization or GLU tessellation.
- New cross-compile gate uses the original CMake include graph to compile actual simulator engine objects. Failure is intentional when a source is not yet portable; diagnostics identify exact files. No VPK or emulator claim.
- Reference for the future full runtime gate: CelestiaVita vita/vita3k-smoke.sh (isolated Xvfb, official emulator/firmware, actual frame markers). Keep BSD and GPL source separated; no Celestia engine code imported.

## B006 — native paths and system fonts
- YsSpecialPath backend routes packaged content to app0:/ and writable data to ux0:data/YSFlightVita, without HOME or /proc/self/exe.
- FreeType implements the upstream font bitmap interface (packed monochrome, grayscale+alpha, RGBA, newline and vertical flip). Host rendering test verifies actual pixels, alpha and reverse orientation; ARM compile is separate. The final VPK must include licensed DejaVuSans.ttf and its license under fonts/.
- These new sources are not yet wired into a linked original executable. No release.

## B007 — full native link gate
The build follows the actual original ysflight64_gl1 CMake archive/object graph, replaces only Vita-specific platform sources, compiles every required object for ARM, compiles the original Mesa GLU tessellator from the pinned 9.0.3 archive, and attempts a real native ELF link against VitaGL/FreeType. Unsupported symbols fail the job; no substitute flight engine. Audio uses the original silent Android backend for this bootstrap only; external browser is explicitly unsupported. Network and missing GL functions remain to validate. No VPK is generated or advertised until linking succeeds. The dependency licenses (including Mesa GLU and font) must accompany any eventual binary.

## B008 — gated package and emulator acceptance
Only after the real ARM ELF links, convert it into SELF, package the original runtime, and attempt two isolated Vita3K boots (ordinary menu and original Honolulu Scenic mission). Native logs require a real presented frame and advancing simulation time, with screenshots. Audio and browser remain unsupported in the offline bootstrap; shader compiler must be available in the emulator for VitaGL. No VPK artifact unless both smoke tests pass; no public release. Full input, takeoff/landing, physical hardware and performance remain separate gates.

## B009 — raster compatibility
Added real screen-space rendering for legacy raster positioning, bitmap glyphs and RGB/RGBA pixel images, with virtual font lists independent of the vitaGL native list limit. Supports original unsigned-byte font calls and bitmap alignment; other display-list and pixel modes remain limited. Compile and Vita3K graphics validation are required before claiming visual parity. No public release.

## B010 — explicit ground UVs
On Vita, the original object-linear ground texture coordinates (S=0.025*x, T=0.025*z) are evaluated per vertex. This avoids desktop-only texture generation without removing the ground texture. Scalar shininess uses glMaterialf. Desktop ground rendering is unchanged. Pending full ARM link and emulator verification.

## B011 — repair 3 failing full-target sources
B010 compiled 324/327 ARM translation units; failures were missing <cstdio> in native startup diagnostics and unavailable dirent::d_ino in two upstream Unix file enumerators. Apply checked adaptations to pinned upstream only for native build, including stat error checks, closedir and extension bounds. The full native gate now skips redundant host compilation (the independent original-linux job still verifies the desktop executable), uses -O1 for faster bootstrap and optionally caches objects. No emulator or VPK claim until gates pass.

## B012 — full linker repairs
B011 compiled 327/327 original and dependency ARM translation units. Link failed on duplicate GLU priority queue symbols (priorityq.c incorporates heap implementation), X11 clipboard, legacy scenery selection names, scalar material and desktop depth-only framebuffer. B012 links the queue once, uses a process-local clipboard, removes editor-only selection names on Vita without removing geometry, uses scalar shininess and reports depth-only FBOs unsupported. A compiled VPK is retained separately from the emulator-approved artifact; no public release. Audio is still silent and native text input is unavailable.

## B012 package success and emulator-only retest
Run 49069047819: 326/326 objects, full native ARM ELF linked, SELF generated, 981-file VPK 11591329 bytes. SHA256 a0ee3455781d0b441c0e072922b23c9ffb32447f1befd72b50c595ab387d72d1. Vita3K reached original startup and loaded UI language but crashed after failing to load libshacccg.suprx. Retest uses the exact same VPK, verifies its hash and installs the verified PSM shader compiler only into disposable emulator storage. No firmware or shader compiler in distributed artifacts. No claim of flight success until the actual gate passes.

## B013 — real Vita and emulator agree on the crash
B012 native ARM startup reaches resource loading; stop reason 0x30002 is the deliberate abort after uncaught std::system_error: Enable multithreading to use std::thread: Not owner. Vita3K retest 49070236579 reproduces the same exception with PSM installed. Link the complete pthread archive to resolve libstdc++ weak thread support references (VitaSDK vita-toolchain issue #103), verify required symbols, and run a real worker/create/join/mutex/condition variable startup probe. No user dump data committed. No release until runtime validation.

## B014 — GL1 display list dispatch
B013 compiled and linked all 326 objects; real pthread probe passed in Vita3K. Original Honolulu mission reached FLIGHT_FRAME frames=13 time=0.0, then faulted at 0x811ccb5a and 0x811cccc2, both inside native VitaGL glCallList (verified B013 symbol table, base 0x81000000). Native VitaGL applies list base to direct calls and does not bounds-check its table. B014 resolves list offsets in the adapter, keeps actual virtual bitmap glyphs, tracks allocated/defined native geometry lists and ignores undefined IDs per OpenGL semantics. Sets scenery font base at allocation and handles GL_LIST_BASE queries consistently. Menu acceptance requires three frame markers rather than one. B013 screenshot showed loading console, not a visually verified interactive menu. No release or functional claim until B014 passes.

## B014 retest — original center joystick prompt
Full B014 VPK compiled and linked, screenshot verified original first-run menu. Original mission drew frames 13/57/117 but currentTime remained 0. Source FsCenterJoystick::RunOneStep waits for Space/Enter/trigger/touch before transitioning to INITIALIZE and RUNNING. Original CI sent no input and stopped as soon as three markers existed. Retest uses exact artifact SHA256 6a8aaa8e063848278ab1beaff06c17cc8528bd6954de6c1a9dd3402b26d8281b, drives actual emulator touch/controller input, captures before/after, and waits for at least three active simulation frames spanning two seconds. No internal timer or state manipulation. Native list allocation failures remain under investigation; passing smoke does not establish full visual or control stability.

## B015 — replace GL1 geometry display lists with VBOs
B014 retest reproduced native list allocation failures and emulator faults, with clock stuck at the initial joystick confirmation. B015 replaces the pinned original GL1 buffer manager only, using interleaved VitaGL vertex buffers, original normals/colors, chunked primitive-preserving draws, and actual upload/draw counters. The built-in self-centering Vita controller confirms the original center dialog after 500 ms of real neutral samples; manual confirmation remains. The physics path remains original; test requires advancing simulation time AND ongoing geometry draws. Point size remains ignored as in upstream GL1. No claim of emulator stability until tested. No public release.

## B016 — expanded engine heap and memory telemetry
Keep ATTRIBUTE2=12 (+109 MiB, theoretical 365 MiB USER_RW budget). Explicit 192 MiB newlib heap for C/C++ allocations; keep existing VitaGL 96 MiB RAM threshold and 4 MiB legacy pool. Remaining memory is shared by GPU allocations, modules, threads and system overhead, not guaranteed free. Record kernel pool and newlib heap use before/after VitaGL initialization and every ten seconds while rendering. Link gate requires the heap override symbol. Build and physical-console memory availability remain to be verified.

## B017 — physical console null-list crash
Physical Vita core dump stop reason 0x30004, PC 0x8112ac54, module base 0x81067000, linked offset 0xc3c54 maps to YsList<FsKillCredit>::DeleteList+2; r0=0, LR maps to FsWeaponHolder destructor. Stack candidates include FsSimulation destructor and FsWorld::TerminateSimulation. Explicit null guards for weapon credit list destruction, append and serialization; compile legacy engine with -fno-delete-null-pointer-checks to preserve intended null checks in legacy YsList methods pending full migration. Log real simulation-state transitions; remove repeated synthetic input during automatic neutral confirmation. The accompanying physical log contained only startup, so do not infer earlier runtime stages from it. Heap 192 MiB retained. No public release.

## B018 — adaptive CPU lanes and compact GPU meshes
Based on the existing original engine's three independent cache/collision jobs and particle sorting. Replace its four dedicated worker threads per pool with one persistent shared pool: caller plus two workers, optional fourth core only if the affinity call succeeds and readback matches. Dynamic atomic task claims, inline nested batches and completion barrier, actual per-lane claims and overlap diagnostics. First physics steps trace clock, parallel begin/end and physics completion; yield in minimum-step timer polling. Preserve all original simulation tasks and timestep. VBO upload stores only used attributes (12/24/28/40 bytes vs 40 per vertex), reuses bounded scratch memory and computes strip/fan indices without a temporary index array; counts actual uploaded bytes. 960x544 and 192 MiB heap retained. Sources studied: pinned captainys/public, VitaGL docs, CapUnlocker, vitaQuake, vitaXash3D, galaxy-vita technical notes. No mandatory plugin/overclock. Actual Vita performance and flight still need validation. Audio and voice backend still silent; native audio restoration is a separate next gate. No public release.

## B019 — restore native sound and gamepad defaults
Native SceAudio output thread (512 stereo samples at 48 kHz), bounded PCM WAV validation/preload, fixed-point interpolation, allocation-free mixing of engine, gun, alarm and up to four effects. Original assets retained. Source mapping follows original ALSA backend; flap events use notice sound because upstream includes no separate flap WAV. Audio telemetry in ux0:data/YSFlightVita/audio.log; host/emulator sound and physical output must be tested. Desktop speech synthesis / voice plug-in still not implemented. Vita default control assignment uses upstream gamepad profile, with right stick throttle-rate/rudder rather than treating the stick as a fixed desktop throttle. Existing custom assignments are preserved. Optional emulator renderer override for comparing OpenGL/Vulkan failures; no public release.

## B020 — proportional Vita flight controls
New versioned native control profile (old ctlassign.cfg is kept untouched). LX/LY linear proportional aileron/elevator; RX rudder; RY relative throttle, forward increases and backward decreases; returning to center holds power. D-pad up extends one flap stage, down retracts one stage; right toggles landing gear; left toggles lights. Square holds actual wheel brakes, Triangle cycles external views and returns to cockpit, Circle idle, Cross maximum including afterburner only on compatible aircraft. L selects weapon, R fires, Select pauses, Start keeps original Escape function. D-pad is no longer used as view hat. Menu keys are suppressed during active flight to prevent duplicated radio/autopilot/afterburner actions; touch remains available. No collision-crash fix claimed until physical dump analysis. Actual control direction and GPU collision stability require physical validation.

## B021 — durable console diagnostics and GPU mitigation
Native sceIoOpen/write/sync/close for startup, thread, state, memory and flight markers. Preserve previous session as native-previous.log, heartbeat every 3 seconds independently of presentation; record initialization stage and crash events. Remove implausible VitaGL free-memory counters. Increase GL1 transient pool from 4 to 8 MiB and reuse screen state across font strings, keeping each glyph draw bounded. These are mitigations, not proof of the physical GPU crash's root cause. The B017 dump confirms render GPU crash; physical retest is required. No public release.
