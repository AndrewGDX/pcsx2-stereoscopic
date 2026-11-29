# ARMCSX2-stereoscopic

Android-first port of AndrewGDX's PCSX2 stereoscopy branch, pinned to
`395e3357742247595da74d94c0af383810c35d4c` (2026-11-28), on ARMSX2
`d4fe08faeb`. Work is on the `stereoscopy` branch.

## Source coverage

The final stereo delta against PCSX2 `v2.8.2` includes the initial implementation
(`b354160e0`), instancing and Full SBS (`3dc4b802d`), 0.1.1 fixes (`0146c39da`),
packed eye-aware rendering (`0ec4d3a35`), revised settings (`08f04a2a6`), live overlay
(`36ae7e0b9`), projection depth (`b885e37d2`), inverted shadows (`675351408`), and
all subsequent AndrewGDX fixes through `395e33577`. Earlier upstream synchronization
commits (`dfb32e9f4`, `8db9c145c`, `60bae0092`) were inspected; their unrelated emulator
updates are not transplanted onto ARMSX2. The source macOS build script and unrelated
Windows capture changes are not needed for this Android build.

Debug Rendering is excluded, including Debug Action, its draw filters, serialized
options, and forced draw overrides. Existing ARMSX2 diagnostics are unchanged.
The remaining 40 overlay settings plus the configurable convergence sequence are
available through Android graphics settings. Overlay placement is adjusted in the
live overlay itself.

## Use

The installed name is **ARMCSX2-stereoscopic**, package `com.armsx2.stereoscopic`.
It installs alongside ARMSX2 and defaults to independent app-private data. Choosing
the same custom data folder explicitly shares its files. The upstream ARMSX2 APK
updater is disabled because it serves a different application package.

Fresh configurations use Half Side-by-Side and the improved packed renderer.
Output also supports Off, Full SBS, and Half/Full Top-and-Bottom. All modes use a
horizontal internal atlas; presentation performs the requested final arrangement.
Android Vulkan additionally offers optional [DisplayXR output](DISPLAYXR.md) through a separately
installed runtime. It requires explicit selection and preserves the existing defaults.

Software rendering stays in 2D. Existing ARMSX2 mono VR duplication takes effect
when stereo rendering is Off.

- Open Settings > Graphics > Stereoscopic 3D for touch controls and global/game settings.
- In a game, use the session menu's Stereo overlay and Cycle convergence actions.
- The first pad's **L1 + L2 + L3** opens/closes the live overlay. D-pad navigates
  and adjusts; Cross confirms, Triangle resets to inherited/default, Circle closes.
  Physical and virtual pads use the same controls.
- Keyboard shortcuts: **Ctrl+Shift+F1** opens the overlay; **Ctrl+Shift+F2** cycles convergence.
- Bindable Android hotkeys are also available for both actions.
- Cycling is temporary; the saved convergence does not change.

Overlay edits preview on the CPU/GS threads and persist on close. An existing game
settings layer selects game scope; otherwise the overlay edits global settings.
Android mirrors committed keys and removed overrides into its settings store, so
regenerating the game's INI preserves native overlay edits.

## Integration details

The port preserves ARMSX2's fractional-scale rectangle ownership, asynchronous
readbacks, staged Android game-settings writes, arcade identities, embedded shaders,
and separate render-target scale for dithering/scan masks. Stereo reuses the logical
draw-state derivation, then evaluates depth and applies both eye transforms on every
draw. The mono device row emitter, copy runs, burst memoization, and native
stencil-counter shortcuts remain bypassed for stereo.

Shared Vulkan, OpenGL, Metal and Direct3D interfaces/shaders are adapted; native iOS
settings and the desktop Qt stereoscopy tab are outside this Android-first port.

## Build and checks

Follow `platforms/android/ANDROID_BUILD_NOTES.md`. Normal build:

```sh
cd platforms/android
PATH="/usr/local/opt/rustup/bin:$PATH" ./gradlew :app:assembleGithubDebug :app:testGithubDebugUnitTest --max-workers=4
```

The default output is `app/build/outputs/apk/github/debug/app-github-debug.apk`.
Java 21 is selected by the project's Gradle daemon toolchain. The configured NDK is
29.0.14206865; use rustup Cargo with `aarch64-linux-android` for librashader.
For this host's existing incremental native build, the documented temporary Gradle
init-script override selects SDK CMake 3.22.1. It changes no project build files.

Standalone numerical tests require no emulator dependencies or BIOS:

```sh
cmake -S tests/stereoscopy -B /tmp/armsx2-stereoscopy-policy -G Ninja
cmake --build /tmp/armsx2-stereoscopy-policy -j4
ctest --test-dir /tmp/armsx2-stereoscopy-policy --output-on-failure
python3 tests/stereoscopy/check_shaders.py
```

The shader check requires `glslangValidator`. Configuration, presentation, overlay,
and input tests are additionally registered with the project's `core_test` target.
Android tests exercise every stereo field's JSON/INI/sparse-override round trip,
inheritance, native commit merging, and exclusion of debug settings; the existing
settings-size tests guard Dex argument-register limits.

## Initial stereo port validation record

The final GitHub debug APK builds successfully with Java 21, NDK 29.0.14206865,
SDK CMake 3.22.1 (temporary init-script override), and librashader enabled.

- Android unit tests: **494 passed, 9 skipped**, no failures (503 total).
- Standalone native numerical/input tests: **27 passed**.
- Offline shader compilation: **120 Vulkan and 120 OpenGL TFX variants passed**.
- APK manifest: `com.armsx2.stereoscopic`, label `ARMCSX2-stereoscopic`, ARM64 only.
- Debug APK signature verifies with `apksigner`.
- Startup reached the welcome screen on the Android 15/API 35 x86_64 AVD with ARM64
  translation, alongside the existing `com.armsx2` install. No app-specific
  AndroidRuntime error was recorded. The AVD's original 1 GB configuration caused
  unrelated system-app ANRs; final startup verification uses a temporary 4 GB RAM
  override without changing the AVD configuration file. The final APK required
  removing this task's earlier stereoscopic test install to free staging space;
  the pre-existing ARMSX2 app was retained.

Delivery artifact (ignored build output):
`platforms/android/app/build/outputs/apk/github/debug/ARMCSX2-stereoscopic.apk`
(109,475,009 bytes), with an adjacent `.sha256` file.

SHA-256: `4fac16fceb123fe9799a4c96ddcfdde64932131b84ac5428644dcbc829517846`.
The APK records implementation commit `426bae262b` in BuildConfig.

The full emulator-linked `core_test` suite is registered but was not built/run on
this Android host configuration. Hardware game rendering, physical controller
behavior, interaction with LSFG/shader chains during gameplay, and Metal/Direct3D
runtime behavior remain unverified. Startup and offline checks do not establish
visual parity with PCSX2.


## Android stereo repair (2026-11-29)

The repair keeps the existing mode values, separation/convergence defaults and
saved global/game settings. It addresses these concrete paths:

- Android GLES rejects `noperspective` without an optional extension. The stereo
  interface now uses equivalent smooth interpolation for GS vertices (`w = 1`),
  with ES 3.1 and 3.2 compilation/link checks.
- Android's bundled ImGui 1.92.6 interprets the overlay checkbox's fifth
  `AddRect` argument as flags. The original call aborts immediately; a versioned
  drawing helper supports both Android's and desktop's actual APIs.
- Depth-suppressed effects still render both eyes, including with the improved
  packed renderer disabled. Packed submission no longer bypasses temporary
  depth-feedback cleanup.
- Interlace, Shade Boost, FXAA, shader-chain and presentation-resize outputs
  retain their atlas layout. In particular, resizing an atlas into a mono-tagged
  target previously selected one eye and expanded it over the output.
- Cropping applies both margins separately inside each eye instead of cutting
  a cropped atlas at its midpoint.
- Logical draw-state caching is available to stereo. Per-draw projection/depth,
  clipping, remapping and instancing still run after lookup; the mono device row
  emitter stays bypassed. Source/target layout participates in cache keys.
- Native-scale color readbacks copy the selected eye directly, including CPU
  RGB5A1 conversion. Scaled, compressed, depth and alpha-corrected reads retain
  their conversion paths. Read-stash reuse includes the selected eye.
- DisplayXR validates the imported output's actual dimensions, tests the full
  submission chain without a runtime, and builds its pinned headers in the
  release LTO target. Native UI coverage accumulates correctly on its
  transparent overlay target.

`tests/stereoscopy` now includes the real Android and desktop ImGui draw-list
implementations. `check_shaders.py` also links vertex/fragment interfaces and
reflects stereo uniform offsets from SPIR-V. The GS tests record real renderer
commands on the None backend to compare cached and uncached stereo, two-eye
submission, presentation copies and readbacks without BIOS or games.

The source depth formula and defaults match the PCSX2 reference. No universal
Android depth multiplier or stronger preset was introduced. Physical depth and
performance still require the tester comparison below.

### Tester comparison

Use the same game, save/scene, renderer/driver and settings in each row. Record
emulation speed as well as FPS; report GPU/device, APK version and runtime version.

| Output | Checks |
| --- | --- |
| Off | Baseline speed at 100%, 25%, and the previously working upscale |
| Half/Full SBS and TAB | Both complete eyes, visible disparity, swap, cropped borders; repeat at 100% and 25% |
| Stereo overlay | Open directly from the paused session menu, adjust depth, close/reopen; repeat pause/resume and confirm saved scope |
| DisplayXR passthrough | Complete atlas halves; compare with ordinary Half SBS |
| DisplayXR test pattern | Red left / blue right views with displaced white bars; disable pattern after this check |
| DisplayXR woven | Both eyes lit, depth, tracking, overlays, both orientations, background/resume, retry and runtime loss |

Enable the opt-in diagnostics in [DISPLAYXR.md](DISPLAYXR.md) while collecting a
short reproduction. A low depth-draw count points to classification/settings;
large CPU draw or weave times identify a different bottleneck than pixel fill.
No local emulator startup result establishes physical-panel correctness or a
specific game-speed improvement.

### Repair validation

- Standalone policy/submission tests: **37 passed**. Actual bundled ImGui tests:
  **2 Android and 1 desktop passed**, including reproduction of the original
  Android assertion and the corrected draw path at multiple UI scales.
- Emulator-linked stereoscopy configuration, input and depth tests: **44 passed**.
- Renderer/texture/presentation regression selection: **249 passed**, including
  all 7 new stereo draw tests. Tests use the None backend and record commands;
  they do not verify GPU pixels or measure device performance.
- Android unit tests: **495 passed, 9 skipped**, no failures (504 total).
- Offline shaders: **480 compiled variants and 48 linked vertex/fragment
  interfaces passed** across Vulkan, desktop OpenGL, GLES 3.1 and GLES 3.2.
  SPIR-V reflection also verifies stereo constant-buffer member offsets against
  the C++ layout assertions.

The host-linked tests required a temporary Clang VFS adapter for unrelated stale
x86 FPU field names and a missing FPU-hack macro in this checkout. The adapter
lives under `/tmp/armsx2-stereo-host-test-adapter`, is not part of the patch and
does not change the GS sources. No EE/JIT execution was tested through it. The
entire host test suite is not claimed to pass: an unrelated software-palette
test aborted, and the exhaustive parser stress selection was stopped. The
reported 249-test selection excludes the software-palette suite.

Earlier debug/release repair builds passed AVD installation, frontend startup
and background/resume checks. The user stopped the AVD before the final GLES
shader corrections; it was left stopped. The final shader-corrected artifacts
have build/offline validation only. BIOS/game execution, physical-panel output,
eye tracking, overlay appearance during gameplay and speed improvements require
external tester confirmation.


### Repair artifacts

Both GitHub APKs built successfully with Java 21, NDK 29 and the temporary SDK
CMake 3.22.1 override. The release core uses LTO. Version
`2.6.1-stereo-repair1`, package `com.armsx2.stereoscopic`, label
`ARMCSX2-stereoscopic`, ARM64 only, minimum API 26. Both are signed with the
repository's debug signing configuration, including the release variant.
Signatures verify with `apksigner`. The final GLES shader sources were verified
byte-for-byte inside each APK's native core. The optional OpenXR loader is
packaged, all eight DisplayXR JNI exports are present, and the core retains no
direct OpenXR loader dependency.

Files are in `platforms/android/app/build/outputs/apk/github/{release,debug}/`;
each APK has an adjacent `.apk.sha256` file. Use the release APK for speed
comparisons and the debug APK when collecting assertions/crash reports.

| Variant | File | Bytes | SHA-256 |
| --- | --- | ---: | --- |
| Release | `ARMCSX2-stereoscopic-stereo-repair1-release.apk` | 60,629,340 | `8f6dc9d8077844d6142b5cc6b0c0e370a7b47f600be48c1903920c65339d1a62` |
| Debug | `ARMCSX2-stereoscopic-stereo-repair1-debug.apk` | 95,559,232 | `acf070acfcb64fea36fb65e6e2e6e1e623af16e4cf715d66a9bdc75e25678547` |
