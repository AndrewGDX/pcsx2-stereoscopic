# Meta stereo in an Android window

The universal Android APK includes a `meta` stereo output. It keeps the ordinary
resizable Android activity and sends the game's existing stereo rendering to the
Horizon OS compositor through the game SurfaceView. It does not start an immersive
OpenXR session or change the game camera with head movement.

Depth requires Horizon OS exposing Meta VR OS API 207 or later. Quest 2, Quest 3,
Quest 3S, Quest Pro and other Horizon OS devices are detected through the Meta
utility library; feature availability is checked separately. A model name alone
does not establish API availability. Unsupported systems retain 2D rendering.

## Selection and compatibility

On the first launch of this feature on Horizon OS, the global stereo output is
set to `meta`. Existing per-game overrides win. Subsequent manual choices survive
restarts. The initialization marker is in Android's no-backup directory and is
not included in exported emulator settings. Reused-folder recovery runs before
this initialization.

Select another output in Graphics > Stereoscopic 3D, or in the native stereo
overlay. SBS/TAB keep their ordinary packed output even on Quest. DisplayXR keeps
its existing runtime and permissions. A saved `meta` choice remains visible when
unavailable, with a reason; it falls back to 2D without rewriting the choice.

Hardware rendering is required. Both Vulkan and OpenGL use the shared full-SBS
presenter. Software rendering stays mono. A loaded, paused game retains stereo;
returning to the library restores mono composition. Output rotation, frame
generation and legacy phone-VR duplication are bypassed while `meta` is selected.
Saved settings remain intact. Output resolution/scaling are interpreted per eye.

## Quest Touch controls

On Quest 3 and 3S, open **Settings → Devices → Controllers → Gamepad mode**
in the headset and finish the tutorial. With the game focused, press **Menu +
Meta** together. Look for the Gamepad mode notification. Press Meta to exit.
Horizon OS controls availability for each app. If the notification never
appears, use a Bluetooth pad or point and click the on-screen controls.

Both thumbsticks stay analog. A/B/X/Y map to Cross/Circle/Square/Triangle,
grips to L1/R1 and index triggers to L2/R2. The Touch D-pad chord has no
default PS2 binding. The game uses the existing controller settings, including
custom bindings. Horizon OS gives a connected Bluetooth gamepad priority.
After disconnecting it, press Menu + Meta to resume Touch input.

To test, try both sticks and all eight buttons in a game, then connect a
Bluetooth pad and verify that it controls Player 1 and retains its D-pad.
Check the same game on a phone with a physical gamepad.

See [Meta's Gamepad mode instructions](https://www.meta.com/help/quest/1111200335142463/).

## Rendering and lifecycle

The JSDK is a compile-only dependency; Horizon OS provides its implementation.
The small utility library is packaged. Direct platform calls live in a separate,
R8-kept class reached only after runtime detection and the API-version check.

The SurfaceView's requested dimensions are the logical per-eye size. The Meta
API expands its buffers to full SBS (`2W x H` for `W x H` per eye). Native code
reads actual ANativeWindow dimensions before accepting a transition, preventing
double expansion or presentation into an old-sized buffer. Native ImGui content
is laid out once per eye and copied into both buffer halves; Compose UI remains
at Android panel depth.

Mode changes use a generation-tagged, asynchronous handshake: suppress new
presentation, drain queued GS work, apply composition and size on the Android UI
thread, hand the matching window dimensions to MTGS, then commit runtime stereo
readiness and resume presentation. An opaque Android overlay covers the game
during the transition. Late work from destroyed surfaces or superseded requests
cannot commit. A failed stereo transition retries mono; if mono restoration also
fails, the old surface is discarded and ordinary presentation resumes.

## Automated verification

From the repository root:

```sh
cmake -S tests/stereoscopy -B /tmp/armsx2-meta-policy -G Ninja
cmake --build /tmp/armsx2-meta-policy
ctest --test-dir /tmp/armsx2-meta-policy --output-on-failure
```

From `platforms/android`:

```sh
./gradlew :app:testGithubDebugUnitTest
./gradlew :app:assembleGithubDebug
./gradlew :app:minifyGithubReleaseWithR8
```

The existing librashader dependency requires a Rust compiler with the
`aarch64-linux-android` standard library installed. On this workspace, the
successful APK build used `RUSTC` pointing to the installed stable toolchain's
`rustc`; the default Homebrew compiler lacked that target. No toolchain or build
configuration change was committed for this environment issue.

Check the built APK from the repository root:

```sh
python3 tests/stereoscopy/check_meta_apk.py platforms/android/app/build/outputs/apk/github/debug/app-github-debug.apk
```

The packaging check verifies the native JNI exports and guarded class names,
and rejects accidentally bundled OS JSDK stubs. It also accepts a minified DEX
directory for checking the R8 boundary without assembling another APK.

The core `core_test` target also covers mode serialization, runtime-only
readiness, and full-SBS aspect ratio; `gs_vertex_tests` covers stereo draw regressions.
Standalone tests cover stale acknowledgements,
surface recreation, capability/renderer loss, device-mode filtering and copying
native overlays into both eyes. JVM tests cover per-eye buffer sizing, one-time
default eligibility and settings persistence/overrides.

## Quest launch regression (issue #3)

With the default 65% OSD scale, start a game in a 500×800 panel. Check that
the game reaches its first frame, then resize the panel and toggle Meta output.
The native overlay should retain its per-eye size. Repeat with Vulkan and OpenGL.
The Android and desktop ImGui tests run the first frame at this scale with
assertions enabled. Headset composition still needs device testing.

If launch fails, collect the emulator log and Android crash log immediately
afterwards (`adb logcat -b crash -d`). Include the APK version and panel size.
Look for the `Meta:` overlay initialization, surface commit or fallback messages.
The OpenXR permission belongs to the separate DisplayXR path.

## External tester checklist

No hardware or Android emulator validation was performed for this implementation.
Use the same APK for the following checks and record the model, Horizon OS API
version, renderer, selected mode, buffer size and any status reason.

1. On API 207+ Quest 2 and Quest 3, launch into a normal floating library window.
   Start a hardware-rendered game and verify depth in the headset, left/right eye
   order, eye swapping and separation/convergence controls. Test Vulkan and OpenGL.
2. Check 4:3 and 16:9 games, window resizing, explicit output resolution and hardware
   scaling. Each eye should have the intended aspect ratio and complete image.
3. Open native OSD/stereo controls and Android settings/touch controls. Native
   overlays should be readable in both eyes at panel depth, with correct clipping
   and input positions. Check transitions for visible packed/mono frames.
4. Pause/resume, return to the library, restart a game, background/resume the app,
   recreate the surface and rapidly switch modes. Check for hangs or hidden output.
5. Switch to software rendering and back. Check mono fallback and stereo recovery.
6. Change the global output manually and restart. Verify that it is preserved;
   a per-game override must still take priority over the initialized global mode.
7. On older Horizon OS, verify normal 2D launch and the unavailable explanation.
8. On ordinary Android, verify unchanged defaults and SBS/TAB. Import settings with
   `meta` selected and verify 2D fallback. On a DisplayXR device, check its normal
   setup, physical stereo output, overlays and fallback.

Screenshots and recordings alone do not verify binocular depth.

References: [Stereo surface composition](https://developers.meta.com/vr/documentation/android-apps/stereo-surface-composition/),
[SurfaceView API](https://developers.meta.com/vr/reference/metavr-os-jsdk/v207/class_metavr_view_surface_view_ext/),
[JSDK integration](https://developers.meta.com/vr/documentation/android-apps/metavr-os-jsdk-integration-guide/),
[utility library](https://developers.meta.com/vr/documentation/android-apps/metavrx-os-utility-library/).
