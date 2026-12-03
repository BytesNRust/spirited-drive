# Experimental Android build

This builds the SDL3 engine as an ARM64 Android application. It is a development
port, not an official Android release. Android 10 (API 29) or later is required.
The APK includes only the engine and the repository's own assets. The player
supplies the supported PC Special Edition CD files, as on the desktop platforms.

## Build on Linux

Install CMake 3.24+, Ninja, Python 3, Git, a JDK (17 recommended), Android SDK
platform 34, Android SDK Build Tools and NDK r27d. Set `ANDROID_HOME` to the SDK
directory and `ANDROID_NDK_HOME` to the NDK directory, or pass `--sdk` and `--ndk`.

```sh
python3 tools/package_android.py
```

The script checks out the same pinned SDL 3.4.10 commit used by the desktop
release workflows. `--sdl-source DIR` uses an existing checkout at that commit.
It builds `libSDL3.so` and `libmain.so`, compiles SDL's Java host and the game
activity, packages engine assets, then aligns and signs the development APK.
The output is `build/android/Spirited-Drive-Android.apk`. The development signing
key stays in the ignored build directory; keep it to install updates in place.

`--native-only` builds the libraries; `--package-only` repackages existing ones.
`--out`, `--build-tools` and `--android-jar` override the output and SDK paths.
With a newer JDK that the SDK's D8 does not support, use `--r8-jar PATH` with a
compatible D8/R8 jar, or switch `JAVA_HOME` to JDK 17. No SDK or game downloads
are performed by the script. Development APKs set `TNFS_NO_SEND=1`, so update
checks and usage reporting stay disabled.

## Install and supply game files

Enable USB debugging and connect the device. Extract your supported PC Special
Edition CD to a local folder containing `NFS_WIN.EXE`, `FRONTEND`, `GAMEDATA` and
`SIMDATA`, then run:

```sh
python3 tools/install_android.py build/android/Spirited-Drive-Android.apk --data /path/to/CD
```

Use `--serial SERIAL` with multiple devices connected. The helper streams those
four entries into the app's private `files/gamedata` folder through `adb run-as`;
root is not required. The APK is deliberately debuggable for this workflow.
No CD executable is run: the engine validates it and reads the tables it needs.

The app replaces its extracted engine assets when their content changes, and
keeps player settings and saves separately in `files/user`. Installing an APK
with the same signing key using `adb install -r` preserves both. Uninstalling
the app deletes its private copies and saves.

This version has no in-app CD-folder or ISO picker. It needs a physical gamepad;
it does not add touch driving controls. It is a sideloaded development build,
not a Play Store package. Other Android devices and ABIs have not been tested.

## Pocket Classic / GammaOS profile (opt-in)

```sh
python3 tools/package_android.py --pocket-classic
python3 tools/install_android.py build/android/Spirited-Drive-Pocket-Classic.apk --data /path/to/CD
```

The default build leaves the controller mapping and original pause behavior
alone. This build option sets the app's `pocket_classic_controls` metadata,
which supplies the `TNFS_POCKET_CLASSIC=1` SDL hint. Only with that hint does the
engine remap GammaOS's virtual `045e:0b13` controller to digital L2/R2 events.
Otherwise its initially centered trigger axes can look like a half-held brake.
Real Xbox controllers in the default build retain SDL's normal analog mapping.

On first installation the optional profile seeds Restored '96, 4:3, fullscreen,
60 Hz, 1x render scale and two render workers. Existing player settings are not
overwritten. On the tested 1240x1080 display the 640x480 picture is scaled to
1240x930 at y=75, without cropping or stretching. Stock, Restored and Restomod
remain selectable in the game.

- D-pad: menus and steering.
- A/B: confirm/back in menus, accelerator/brake in a race.
- R2/L2: accelerator/brake; R1/L1: the original gear up/down actions.
- X: camera; Y: handbrake; Select: horn; Start: the race menu.
- D-pad up/down in a race: nitro/look back, when the game mode enables them.

GammaOS should expose L2/R2 as normal gamepad buttons; disable any per-app
keyboard actions that intercept those buttons. The profile hides the software
keyboard for controller play. Text entry and network chat with that profile
have not been tested.

## Validation

The initial port was exercised on a Retroid Pocket Classic running Android 14
with GammaOS's virtual controller. Input was injected into the physical Retroid
input source and passed through GammaPad, Android and SDL; this was automated
device validation, not a human button test. A race, gas, braking to a stop,
both steering directions and the race menu were inspected on-device.

The native helper tests cover the opt-in controller boundary and absolute asset
paths. Packaging tests verify that the default manifest does not enable the
Classic profile, asset changes invalidate extraction, and asset symlinks cannot
pull in files from outside the engine asset tree. No original game files or
derived screenshots are part of the change.
