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
and separate render-target scale for dithering/scan masks. Stereo draws bypass
state-table reuse, copy runs, burst memoization, and native stencil-counter shortcuts
that do not describe the stereo atlas. Mono rendering retains those optimizations.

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
