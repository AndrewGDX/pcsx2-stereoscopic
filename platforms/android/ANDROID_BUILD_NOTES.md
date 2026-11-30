# Android debug build and startup test

Build and smoke test performed on 2026-11-24 from commit `1e0baabf5d` on an Intel macOS host. The result is a debug-signed GitHub-flavor APK, intended for development and sideload testing, not production distribution.

## Prerequisites

- Android SDK with platform 37, build tools, platform-tools, NDK `29.0.14206865`, and CMake `3.31.6` (the version configured by the project).
- Java 21 for the Gradle daemon; the wrapper uses Gradle 9.4.1 and the project's daemon toolchain configuration.
- Rust with Cargo and the `aarch64-linux-android` target for the optional librashader shader library. Install it with `rustup target add aarch64-linux-android` and ensure the Cargo found by CMake belongs to that toolchain.
- Network access for Gradle dependencies and native dependencies, including librashader and its Git submodules. The first build can take considerable time and disk space.

## Normal build

From `platforms/android`:

```sh
rustup target add aarch64-linux-android
./gradlew :app:assembleGithubDebug
```

The APK is written to `app/build/outputs/apk/github/debug/app-github-debug.apk`. The project filters native binaries to `arm64-v8a`. If Cargo is not found, the build configuration can disable librashader; check the CMake output when shader support is needed.

## What was done on this host

The project-pinned CMake 3.31.6 was missing, and its SDK download was slow. The SDK download eventually completed, but the successful build used the already installed SDK CMake 3.22.1, which satisfies the project's declared CMake minimum, via a temporary Gradle init script (no project build file changes):

```groovy
gradle.beforeProject { project ->
    if (project.path == ':app') {
        project.afterEvaluate {
            project.android.externalNativeBuild.cmake.version = '3.22.1'
        }
    }
}
```

The initial Cargo found by CMake was Homebrew's `/usr/local/bin/cargo`, whose toolchain lacked the Android Rust standard library. The installed rustup executable was not on the default PATH. The Android target was added using `/usr/local/opt/rustup/bin/rustup target add aarch64-linux-android`. For the existing incremental build, CMake's cached Cargo path was updated and the build resumed using rustup's toolchain:

```sh
# Run from platforms/android; the .cxx hash is specific to this build configuration.
/Users/andrew/Library/Android/sdk/cmake/3.22.1/bin/cmake \
  -S app/src/main/cpp -B app/.cxx/Debug/3cge3h2w/arm64-v8a \
  -DCARGO_EXECUTABLE=/usr/local/opt/rustup/bin/cargo
PATH="/usr/local/opt/rustup/bin:$PATH" \
  ./gradlew -I /tmp/armsx2-cmake-init.gradle :app:assembleGithubDebug --max-workers=4
```

For a fresh build, put the desired rustup Cargo on PATH before the first CMake configuration, or explicitly configure `CARGO_EXECUTABLE` for the Android CMake build. Changing CMake arguments through Gradle can create a new `.cxx` directory and trigger a full native rebuild. The build produced compiler and manifest warnings but completed successfully. The APK was about 90 MB, with SHA-256 `2b2e041c52e71a2faf76e4dc56d6cc46a6cf45c8119edbd7b198e5427899e78b`.

## Emulator smoke test

The `Small_Phone_API_35` AVD was started with the SDK's current emulator executable, `$ANDROID_HOME/emulator/emulator`. The older executable on PATH pointed to an invalid installation. The device ran Android 15, reported `x86_64,arm64-v8a`, and used ARM64 translation for this APK. With the device connected:

```sh
adb devices -l
adb install app/build/outputs/apk/github/debug/app-github-debug.apk
adb shell monkey -p com.armsx2 -c android.intent.category.LAUNCHER 1
adb shell pidof com.armsx2
adb shell dumpsys activity activities
adb logcat -d --pid="$(adb shell pidof com.armsx2 | tr -d '\r')" -s AndroidRuntime:E '*:E'
```

Installation succeeded; the splash screen advanced to the welcome setup screen, `com.armsx2/.Main` was resumed, and the process remained alive with no error-level entries in its process log during the check. The emulator's unrelated Bluetooth service had earlier crash entries in the system log. This was a startup smoke test only: setup, BIOS loading, game execution, graphics, and audio were not tested. ARM translation in an x86 emulator is not a substitute for testing on a physical ARM device.

## Half-Life stereoscopy test on Small Phone — 2026-11-29 (changes reverted)

The goal was to copy Half-Life, its desktop PCSX2 save state, BIOS and compatible settings into Android ARMSX2, load the saved scene in stereoscopic mode, and capture an Android gameplay screenshot. The game eventually reached its title screen and displayed one frame after the user loaded the save, but the Android virtual device then crashed. No stable gameplay screenshot was obtained. The source changes described below were reverted at the user's request; this section records the experiment, not the behavior of the current source tree.

### Environment and transferred files

- Host: Intel `x86_64` Mac, macOS 15.8.3. No physical Android device was used.
- AVD: `Small_Phone_API_35`, Android 15/API 35, `emulator-5554`, reporting `x86_64,arm64-v8a`. ARM64 APK code ran through the native translation bridge, whose logs use the name `berberis`.
- SDK Android Emulator: 36.6.11.0, build 15507667, launched from `~/Library/Android/sdk/emulator/emulator`. The AVD initially had no ARMSX2 installation. It had a 720×1280 display and a roughly 5.8 GB data partition with limited free space.
- Installed app: `com.armsx2.stereoscopic`, activity `com.armsx2.MainActivity`, GitHub debug flavor, version code 1088. The initial existing APK identified itself as `2.6.1-displayxr-test1`; the later rebuilt APK identified itself as `2.6.1`.
- Game source: `/Volumes/Windows 10/Games/PlayStation 2/Half-Life [SLUS-20066].chd`, 280,693,243 bytes. Destination: `/sdcard/PS2/games/`. Source and destination SHA-256 matched: `e52a6ab6c54552a1e28d755cf77e67cb7cf64d2425371c394d72e3a88aae6a7e`.
- Save source: `~/Library/Application Support/PCSX2/sstates/SLUS-20066 (A880AE9B).01.p2s`, 9,147,017 bytes, saved on November 29 at 08:13. It was copied through `/sdcard/Download/` into `/sdcard/Android/data/com.armsx2.stereoscopic/files/sstates/`. The desktop `.backup` state was not used.
- BIOS source: `~/Library/Application Support/PCSX2/bios/Sony PlayStation 2 BIOS (E)(v2.0)(2004-11-04)[SCPH50003].bin`, plus its matching `.mec` and `.nvm` files. All three were copied to `/sdcard/PS2/bios/` and imported through setup. ARMSX2 stored sanitized filenames under its app data `files/bios/` folder and recognized BIOS v2.00.
- Desktop configuration source: `~/Library/Application Support/PCSX2/inis/PCSX2.ini`. No Half-Life-specific INI was present in the desktop `gamesettings/` directory. Forty supported stereoscopy fields were mapped into Android's `config.global` JSON in `shared_prefs/ARMSX2.xml`; this was not a wholesale replacement of the Android configuration. Key settings were `Half SBS (Side-by-Side)`, separation 32 and convergence 150. Desktop-only stereo fields were not imported. The older `PCSX2/GameFixes/Half-Life.ini` on the Windows partition was inspected but not installed.
- Setup used app-private external storage: `/sdcard/Android/data/com.armsx2.stereoscopic/files/`. The initial SAF library grant covered `/sdcard/PS2`, so the BIOS also appeared as a library item. After reinstalling, the test library was narrowed to `file:///storage/emulated/0/PS2/games` with the GitHub build's `MANAGE_EXTERNAL_STORAGE` app-op enabled.

### Failures and diagnostic changes

1. **Emulator model restriction.** Setup completed and the game was recognized, but the app displayed “Android Emulator is not supported”. `isAndroidEmulator()` checks whether `Build.MODEL` starts with `sdk_`. A first temporary build disabled that condition and restored the source afterward. The later diagnostic change allowed AVD launches only when `BuildConfig.DEBUG` was true. Release builds retained the restriction.
2. **ARM timer instruction crash.** Booting a game aborted with SIGILL on the MTVU thread. Disassembly confirmed that instruction `0xd53be014` was `mrs x20, CNTFRQ_EL0` in `common/Linux/LnxMisc.cpp`. Disabling MTVU and the IOP thread did not resolve the timer access failure.
3. **Timing fallback experiment.** `ArchTimerFrequency()` was changed to check Android's `ro.kernel.qemu` property before executing any timer register read. When it was `1`, the function returned zero, selecting the existing `CLOCK_MONOTONIC` nanosecond fallback in both `GetCPUTicks()` and `GetTickFrequency()` (frequency 1,000,000,000 Hz). An Android log message confirmed activation. Both this timing change and the debug model-check change have now been removed.
4. **CPU fault after timing fix.** The log confirmed `Android Emulator: using CLOCK_MONOTONIC timing (1000000000 Hz)` at 08:43:50. The app then aborted on the CPU thread with `Cannot process signal 11`. The guest backtrace pointed into anonymous/generated code (`pc 0x111d13354`). A conflict involving fast-memory faults and ARM translation was a working hypothesis, not a proven diagnosis of the instruction that faulted.
5. **Fast memory disabled.** `config.global.enableFastmem` was changed from true to false in the AVD preferences. The EE, IOP, VU0 and VU1 recompilers remained enabled; stereo mode remained Half SBS. The UI warning “Fastmem is not enabled, this will reduce performance” confirmed that the native setting took effect. The user saw the Half-Life title screen, loaded the transferred save and saw one rendered frame before the virtual device crashed. This progressed beyond the earlier CPU failure. Interpreter mode was suggested but was not tested.
6. **Host SwiftShader crash.** ADB lost the entire device, and the emulator process exited with code 139. The macOS report captured at 08:53:34 identifies `qemu-system-x86_64`, SIGSEGV/`EXC_BAD_ACCESS`, faulting thread 13 (`Thread<05>`), with an unidentified top frame followed by `libvk_swiftshader.dylib` frames in `marl::Scheduler::Worker::runUntilIdle()`, `runUntilShutdown()` and `run()`. Startup output confirmed guest Vulkan was using the host SwiftShader ICD, while GLES used the host Intel UHD Graphics 630 translator (OpenGL ES 3.0). This locates the final failure in the host graphics execution path; it does not establish which shader/draw triggered it or prove that ARMSX2 submitted valid Vulkan commands.
7. **Alternate graphics backend.** Lavapipe was recommended because this emulator installation includes `libvulkan_lvp.dylib` and `lvp_icd.json`. The suggested command was `~/Library/Android/sdk/emulator/emulator -avd Small_Phone_API_35 -gpu lavapipe -no-snapshot-load -no-snapshot-save`. The user reported that it did not work either. No new Lavapipe crash report or reproduction was inspected before the rollback request, so its failure cause is unknown.

### Build, installation and evidence

The first attempt to assemble a temporary frontend while skipping native CMake tasks omitted `libemucore.so` from the APK. That intermediate package was replaced with a temporary, zip-aligned and debug-signed APK containing stripped native libraries from the existing build. This packaging workaround was superseded by complete Gradle builds of the timing experiment, including the native target.

The complete experimental builds reused the existing CMake 3.22.1 cache at `app/.cxx/Debug/3cge3h2w/arm64-v8a` through `/tmp/armsx2-timing-cmake.gradle`, using the same version override shown earlier in this document. No Gradle project configuration change was retained. From `platforms/android`, the command was:

```sh
./gradlew -I /tmp/armsx2-timing-cmake.gradle :app:assembleGithubDebug --max-workers=4
```

The final experimental build succeeded, included `lib/arm64-v8a/libemucore.so`, and produced an approximately 92 MB APK at `app/build/outputs/apk/github/debug/app-github-debug.apk`, SHA-256 `f1aec6625f6c9d3c5d2e43ff0c306a363bc4bf800e03b31b373f975bc1a24213`. `git diff --check` passed. Validation consisted of native compilation, complete APK builds and launches on the AVD; no automated timing test or physical-device test was performed.

An in-place update initially failed with `INSTALL_FAILED_INSUFFICIENT_STORAGE`. Trimming caches freed little space. The test APK was replaced using `adb shell pm uninstall -k com.armsx2.stereoscopic` followed by `adb install --no-incremental ...`; app preferences were restored from a local backup. The uninstall removed the persisted SAF folder grant, requiring the local-path library configuration and all-files app-op noted above. An attempted `adb pull` backup of the app's external data stopped on a permission-denied error for `PCSX2-Android.ini`; it was not a complete data backup. The data-retaining uninstall preserved the existing external app data. Preferences were separately backed up and restored using `run-as`.

Useful local artifacts from the experiment (temporary paths may disappear):

- `/tmp/armsx2-timing-verification.log`: logcat for the confirmed timing fallback and subsequent CPU-thread abort.
- `/tmp/armsx2-timing-first-launch.log`: earlier post-fix launch log.
- `/tmp/armsx2-timing-native-build.log` and `/tmp/armsx2-timing-apk-build.log`: native and Gradle build logs.
- `/tmp/armsx2-before-fastmem.xml`: preferences before disabling fast memory; `/tmp/armsx2-fastmem-off.xml` and `/tmp/armsx2-fastmem-verify.xml`: modified and read-back preferences.
- `/tmp/armsx2-fastmem-off-result.png`: Android screenshot showing the fast-memory warning over a black game surface, taken before the user observed the title screen and loaded the save. It is not the loaded gameplay frame.
- `/tmp/half-life-pcsx2-save.png`: image extracted from `Screenshot.png` inside the desktop save state. It shows the Half SBS saved scene but is not an Android-rendered screenshot.
- `~/Library/Logs/DiagnosticReports/qemu-system-x86_64-2026-11-29-085342.ips`: host crash report identifying the SwiftShader worker failure.

### State after rollback

The additions to `common/Linux/LnxMisc.cpp` and `platforms/android/app/src/main/java/com/armsx2/runtime/MainActivityRuntime.kt` were removed, restoring both files to their pre-experiment contents. The original timer code and unconditional Android-emulator model restriction are restored. This notes section is the only retained repository change from this experiment.

The rollback did not rebuild or reinstall the original APK, reset AVD settings, or delete transferred games, BIOS files, save states or temporary artifacts. The installed APK/build outputs may therefore still contain the experimental timing fix, and the AVD preferences may still have fast memory disabled and the imported stereo settings. A fresh build from the restored source will again contain the original emulator restriction and timer behavior. At the final inspection ADB reported no connected devices.

Possible follow-up work, not completed: reproduce under a different host Vulkan driver with fresh logs; test CPU interpreter mode if CPU translation fails again; add Android GS-dump replay integration for repeatable renderer testing; or build an Android x86_64 variant to avoid ARM translation on this Intel host.
