# DisplayXR on Android

ARMCSX2-stereoscopic can submit its stereo output to a separately installed DisplayXR
runtime. The runtime handles display calibration, eye tracking and weaving; the emulator
presents the returned image in its existing Android window. No vendor SDK, display plugin
or runtime is bundled.

The client supports compatible ARM64 Android API 26+ devices with Vulkan hardware
rendering, Android hardware-buffer sharing, foreign queue ownership, sync-file semaphores
and timeline semaphores. Detection uses OpenXR extension versions and physical-display
enumeration, without a Leia brand or vendor-library requirement. The first hardware test
is intended for Lume Pad 2; that does not establish compatibility with every other device.

Physical output, tracking, Compose overlay readability and lifecycle recovery require an
external hardware test. Builds and host tests alone do not verify these behaviors.

## Setup and behavior

1. Install the DisplayXR runtime and a plugin for the device's physical display, and finish
   the runtime's own setup and permissions. The expected runtime package is
   `org.freedesktop.monado.openxr_runtime.out_of_process`. A simulated-display-only runtime
   is insufficient. See the [DisplayXR Android installer guide](https://github.com/DisplayXR/displayxr-installer/blob/main/android-installer/README.md).
2. Return to the emulator and select Vulkan hardware rendering. In Settings > Graphics >
   Stereoscopic 3D, select **DisplayXR** explicitly. Detection never changes global or
   per-game selections. The existing fresh-config Half SBS default remains unchanged.
3. Start a game and grant camera permission when requested. Denial keeps presentation in
   2D. **Retry DisplayXR** in settings, or confirming DisplayXR in the native stereo
   overlay, retries setup and permissions. Permanent denial offers Android app settings.

DisplayXR appears first when the runtime is compatible. A saved DisplayXR selection stays
visible when unavailable, with a reason and setup link. An instance created before the
runtime was installed may need a new game/device or an app restart to enable extensions;
the status explains that case.

Only foreground gameplay uses physical 3D. Paused screens and frontend menus use 2D.
Separation, convergence, game-UI depth and eye swapping remain available. Eye tracking
controls the runtime's weave; it does not add head-tracked game projection.

While selected and usable, the game surface uses its native layout resolution and either
landscape orientation. Hardware scaling, explicit output-resolution overrides and renderer
rotation are temporarily bypassed. LSFG is bypassed whenever DisplayXR is selected. Saved
settings are retained and take effect again after leaving the mode.

Native ImGui/OSD and the live stereo settings overlay are submitted once as a full-window
mono overlay. A frame whose UI pass draws nothing submits no overlay. A frame whose UI is
identical to the previous accepted submit skips the overlay copy and tells the runtime the
overlay is unchanged, so it can reuse its filtered copy. Compose touch controls and bezel
artwork remain Android layers above the game; they are not captured into the runtime
overlay. Their appearance on the physical panel is part of the tester checklist below.

Failures preserve the saved mode, show a reason and fall back to mono. Resume, runtime
package changes and explicit retry recheck compatibility. Device/driver loss uses ARMSX2's
existing Vulkan device recovery. Persistent driver failure can require restarting the app.

## Rendering and lifetime

The existing packed/instanced renderer produces both eyes without requiring PPSSPP's
multiview feature. A window-sized half-SBS atlas is rendered before the swapchain UI pass.
The runtime receives one full-window rect, the stereo atlas and the mono native UI as shared
hardware buffers. The returned woven output is copied at matching dimensions, without an
application-side rotation or resize. Window origin, size and Android display ID accompany
submission.

Desired output, effective stereo allocation and per-frame weaving readiness are separate.
Pause, camera prompts and temporary geometry mismatches select mono presentation without
reallocating stereo game targets. Actual layout changes use the existing CPU/MTGS settings
route, back-queue drain, old-layout readback and cache invalidation.

Acquire sync-files cover input writes and previous output reads. Release sync-files are
imported before consuming woven output. Foreign queue ownership transfers and extra frame
fences retain the hardware buffers, captures and command pools through their last GPU use.
Capture identity survives command-buffer spills. Surface loss closes the session; device
teardown releases resources before destroying the Vulkan device. There is no per-frame CPU
pixel readback or device-idle wait.

The shared input and overlay buffer identities stay constant until their dimensions change,
avoiding churn in the runtime's single-entry Vulkan import caches. Per-frame slots retain
the buffers through their last GPU use, including across resize. A GPU semaphore orders the
next input writes after the previous runtime release and output copy; reuse adds no CPU wait.
Window geometry is bound once per session and again only when its origin, size or display
changes. Failed binds are retried without caching the failed geometry.

The OpenXR loader and its application Context remain alive for the process. Native threads
attached by the bridge remain attached until thread exit, preserving the loader's cached
JNIEnv. Activity generations reject stale probe results and frame submissions. Savestate
formats and shader-cache key layouts are unchanged.

## Source and dependencies

- ARMSX2 stereo baseline: AndrewGDX commits `f92efd5b0e`, `b5337498e3`, `426bae262b`,
  and `99674a834b`.
- PPSSPP reference: local `stereoscopy` through `399a3342b9`, including `08cb6cfddb`,
  `417d582801`, the fixes consolidated in `18cb300747`, pre-swapchain capture in
  `1fac9add2f`, and JVM lifetime fix `107f58c680`. The earlier individual DisplayXR
  commits on `backup/displayxr-before-squash` are represented by that final source.
- Android OpenXR loader: `org.khronos.openxr:openxr_loader_for_android:1.1.63`.
- OpenXR headers: SDK release-1.1.37, `be392bf6949adeeabad5082aa79d12aacbda781f`,
  matching the PPSSPP reference headers.
- DisplayXR headers: runtime v2.70.6, `f80f3b7`; require `XR_DXR_weave` >=20,
  `XR_DXR_display_info` >=22 and `XR_KHR_vulkan_enable2`.

Pinned headers and provenance are in the Android native `displayxr/` directory. The APK's
About licenses include the loader/header licenses and PPSSPP attribution. Provisional DXR
extension changes may require updating the headers and client together.

## Build and local checks

Follow `platforms/android/ANDROID_BUILD_NOTES.md` for the Android toolchain. From
`platforms/android`, with the rustup Cargo on PATH:

```sh
./gradlew :app:assembleGithubDebug :app:testGithubDebugUnitTest --max-workers=4
```

This host's incremental build uses the existing temporary CMake 3.22.1 override described
in the build notes. The repository's configured default remains CMake 3.31.6.

```sh
cmake -S tests/stereoscopy -B /tmp/armsx2-stereoscopy-policy -G Ninja
cmake --build /tmp/armsx2-stereoscopy-policy -j4
ctest --test-dir /tmp/armsx2-stereoscopy-policy --output-on-failure
python3 tests/stereoscopy/check_shaders.py
```

The full core test suite additionally contains configuration/presentation tests, including
non-persistence of runtime DisplayXR readiness. Running the standalone suite does not run
the emulator-linked core suite.

## Tester checklist and diagnostics

Install the testing APK and verify its version/package and checksum. Start with the stock
Vulkan driver and existing BIOS/game configuration; include driver and runtime versions in
reports.

1. On an ordinary phone, check launch, Vulkan/OpenGL games, SBS/TAB and pause/resume.
   No DisplayXR installation suggestion or camera request should appear.
2. On Lume Pad 2 without a runtime, verify the one-time suggestion, guide link and persisted
   dismissal. Install/configure the runtime, return and verify detection preserves the mode.
3. Select DisplayXR; test global settings and per-game Off/SBS overrides across relaunch.
4. Test camera denial, retry, permanent denial, app-settings recovery and Activity recreation
   during permission handling. Confirm 2D fallback and preserved selection.
5. Enable passthrough below. Both atlas halves must contain complete images, including FMV
   and game menus. Check aspect ratio, borders, eye swapping and repeated cached frames.
6. Disable passthrough and verify physical depth, eye tracking, native overlay alignment,
   readable Compose touch controls/artwork and correct input. Compare the no-overlay switch.
7. Exercise both landscape orientations, immersive bars, resizing/multi-window, surface
   replacement, background/resume, pause menus and repeated mode changes. Menus must return
   the panel to 2D. Check saved scaler/resolution/rotation and LSFG settings work after leaving.
8. Stop/remove/update the runtime while playing, retry, and test incompatible graphics
   settings. Verify mono fallback, retained mode and recovery without black-screen hangs.
9. Repeat with Vulkan validation and capture logs across the full reproduction. Check frame
   pacing, hardware-buffer/fd lifetime and retained Activities.

```sh
adb shell setprop debug.armsx2.dxr.passthrough 1
adb shell setprop debug.armsx2.dxr.nooverlay 1
adb shell setprop debug.armsx2.dxr.testpattern 1
adb shell setprop debug.armsx2.stereo.stats 1
# Set each property to 0 to restore ordinary output.
```

Passthrough displays the submitted half-SBS input. No-overlay omits only the native UI
submission, not Compose layers. These switches take effect without rebuilding.

`testpattern` replaces only the captured game atlas with red (left) and blue
(right) views and displaced white bars. Use it together with passthrough to
check eye layout, then turn passthrough off to isolate panel weaving from game
depth. It requires an active DisplayXR session. Turn the pattern off before
evaluating actual game depth or performance.

`stereo.stats` logs a summary approximately every 60 fields: effective
mode, scale, separation/convergence, stereo draws and depth-suppression reasons,
logical state-cache hits, GS draw CPU time, and existing averaged device counters.
DisplayXR additionally reports atlas/window geometry, how many frames copied or
reused the UI overlay, and CPU submission/weave time. These are CPU timings, not GPU
execution time or a physical-panel latency measurement. On a host build the equivalent setting is `ARMSX2_STEREO_STATS=1`.
All diagnostic switches default off; set each Android property back to `0` to
disable it. Diagnostics do not modify saved settings.

The runtime's atlas-capture trigger for the default app identity is:

```text
/storage/emulated/0/Android/data/org.freedesktop.monado.openxr_runtime.out_of_process/files/displayxr_atlas_trigger.com.armsx2.stereoscopic
```

Create it using `adb shell touch` when supported by the runtime. Logs under `DisplayXR:`
identify failing OpenXR calls, session creation and woven output dimensions; Java permission
messages use the `DisplayXR` logcat tag. Include ARMSX2's exported emulog, logcat from launch
through the failure, APK checksum/version, runtime version and passthrough/no-overlay states.

## Local validation record

This records the original DisplayXR test build. For the subsequent Android
stereo repair, artifacts and checks, see
[Android stereo repair](STEREOSCOPY_PORT.md#android-stereo-repair-2026-11-29).

Testing artifact: `ARMCSX2-stereoscopic-DisplayXR-test1.apk` in
`platforms/android/app/build/outputs/apk/github/debug/`, with an adjacent `.apk.sha256` file.
The package remains `com.armsx2.stereoscopic`, label `ARMCSX2-stereoscopic`, ARM64 only,
API 26 minimum, version `2.6.1-displayxr-test1`. It is debug signed and 110,092,055 bytes.

SHA-256: `74ee59b57dc14a6cda1dc114142411e0210aad58fbd92cb2504d0f5cf9f8c9ad`.

- GitHub debug APK and standalone Android GS runner built with Java 21, NDK 29.0.14206865,
  the temporary SDK CMake 3.22.1 override and librashader enabled. The artifact version was
  supplied with `-Parmsx2.versionName=2.6.1-displayxr-test1`.
- Android unit tests: **495 passed, 9 skipped, no failures** (504 total).
- Standalone native stereoscopy/policy tests: **31 passed**.
- Offline shader checks: **120 Vulkan and 120 OpenGL variants passed**.
- APK signature verified; loader/license packaging and all eight DisplayXR JNI exports checked.
  The core has no direct OpenXR runtime/loader dependency; loading remains optional.
- Android 15/API 35 x86_64 AVD with ARM64 translation: installation, welcome-screen startup,
  background/resume and process survival passed, with no app-specific AndroidRuntime/fatal
  errors or DisplayXR/camera prompt. This used a separate temporary AVD data directory with
  8 GB storage and 4 GB RAM because the original AVD lacked installation space. Existing
  AVD apps/data were retained.

The emulator-linked `core_test` suite was not run. BIOS/game execution, physical 3D,
eye tracking, native/Compose overlay appearance and hardware lifecycle/failure recovery
remain unverified. Use the hardware checklist before claiming working physical output.
