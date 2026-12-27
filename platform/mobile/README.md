# Android / iOS port

This port keeps the desktop runtime and SDL3/SDL_GPU renderer, and packages the
same recompiled game for Android and iOS.

## Prerequisite: generate the game code on a desktop host

ROM-derived C++ is never committed. Build the desktop game once from your ROM
set; the mobile builds read its generated code through `M2_GEN_ROOT`:

- Android: `build-daytona/gen/` (the `daytona` set, Revision A), made by
  `./scripts/docker-build.sh` on Linux.
- iOS: `build/gen/daytona93*` by default (`./setup.sh`,
  `python3 scripts/recompile.py`); set `M2_GEN_ROOT` for another folder.

## Android (beta)

Built on Linux in Docker, nothing else installed:

```sh
./scripts/docker-build.sh                    # once: the game recompiled from your ROM set
./scripts/docker-build-android.sh            # the APK
./scripts/docker-build-android.sh --bundle --install   # test build with your ROM, cars and textures, onto the phone
```

- The image `docker/android-build` pins every tool: JDK 17, Android SDK 36,
  NDK 28.2.13676358, CMake 3.31.6, Gradle 9.1.0 (Android Gradle Plugin 9.0.0),
  adb. Gradle takes `-Pm2RomSet` (default `daytona`), `-Pm2GenRoot` (default
  `build-daytona/gen`) and `-Pm2Bundle`; the APK's version is `VERSION`.
- `--install` installs with adb inside the container (the phone over
  `/dev/bus/usb`, your user in `plugdev`) and starts the game; `--logcat`
  shows its log (tag `daytona`, plus SDL's). The debug signing key is kept in
  `build-android/home/.android`, so updates install over the last build.
- `--bundle` packs `roms/daytona.zip`, `cars/` and `textures/hires.m2tex` as
  the APK's assets (`bundle/manifest.txt`), copied into the game's data at its
  first start (`src/app/android_bundle.h`). For your own phone only: never
  share it.
- The APK is `app/build/outputs/apk/debug/app-debug.apk`, arm64 only,
  Android 8 (API 26) or newer.

What the phone runs: the desktop app whole (the PC home with its 3D scene,
Solo and Online, the settings, the Cars tab, the AI textures, the About
screen), its own parts under `M2_TOUCH`: the touch controls, the test bundle,
the log to logcat (`src/app/android_log.h`) and to
`Android/data/com.boucydesigns.daytona/files/logs/`, and the phone's image quality
levels (`src/app/quality.h`, measured at the first start; a race that slows
down lowers the level by one). The picture fills the screen in its own shape
with the HUD at the edges. FSR 1 and HDR are PC only. The game starts in the
phone's language (Portuguese, French or English: `lang/*.po` are packed as
assets). Online, the phone keeps its Wi-Fi awake with a light ping, and a call
or another app in front during a race drops it from the room's link at once;
back in front it rejoins the race.

Checked on a Galaxy S23+ (Snapdragon 8 Gen 2, Adreno 740): High quality (MSAA
4x, anisotropic 16x, every car option, bloom) at 60 frames a second, online on
Wi-Fi as smooth as a PC.

The game needs Vulkan with depth clamping (SDL_GPU, no OpenGL fallback). GPU
startup failures show a **Daytona Error** dialog and log the drivers; a phone
with a Mali-G715 did not start in beta 0.9. To report one:

```sh
adb logcat -d -s daytona SDL SDL/APP SDL/GPU AndroidRuntime libc
```

The package uses SDL3's `SDLActivity`, builds SDL as `libSDL3.so` and the game
as `libmain.so`. SDL handles Bluetooth and USB gamepads; **Browse...** opens
the phone's file picker for a ROM set (`content://`, read through SDL).

## iOS

Requirements: macOS, Xcode, CMake, and an Apple signing identity for installation on a
physical device.

```sh
platform/mobile/ios/build.sh
```

That generates an Xcode iOS project and builds `daytona.app`. Open the generated
`daytona_recomp.xcodeproj`, select your Team under Signing, then deploy to the device.
The bundle opts into Files document sharing/open-in-place so the user's ROM archive can
be made available to the launcher.
On iOS, Browse opens the native Files document picker and imports a private copy
before the existing ROM checks. Choose your daytona93 ZIP/7z from On My iPhone,
iCloud Drive, or another Files provider. Each selection keeps a separate copy,
so an invalid selection cannot overwrite an earlier import. The launcher uses
the screen safe area; drag blank space vertically or use its right scrollbar
to reach the remaining options and Start button.

For an unsigned IPA to sign and install through AltStore:

```sh
UNSIGNED=1 platform/mobile/ios/build.sh
```

The output is `build/ios/Daytona-unsigned.ipa`, containing the arm64 iPhoneOS app
inside `Payload/daytona.app`. This mode disables Xcode code signing; AltStore
must sign the IPA before installation. It does not bundle a ROM archive. Set
`M2_GEN_ROOT` if the generated sources are outside `build/gen`, and `BUILD_DIR`
to select a different output directory. Tested on devices (2026-10-06): Android and
iOS play with no issues reported.

## Touch controls

Touch and physical controls work together; a gamepad uses the desktop's
bindings. During a race (`src/app/touch_controls.h`, `src/app/touch_overlay.h`):

- **Steering**, lower left: put a thumb down and slide sideways; the ring with
  a steering wheel follows from where it landed. With the manual gearbox, a
  flick up or down on it shifts gear (the ring shows the arrows).
- **Brake** (red) and **accelerator** (green), lower right, round: a thumb can
  slide from one to the other.
- **View**, above the brake: each tap moves to the next of the four views.
- **Menu** and **Start** (a power symbol), top left: Menu pauses and goes back
  to the home's Resume and New race (on iOS, to the launcher).

The controls scale with the screen's safe area and are off while the home
shows. Releasing a finger, pausing or going to the background clears held
input.

## Settings on a phone

The PC's settings, drawn for a finger under `M2_TOUCH` (`src/app/launcher.cpp`):

- **Scrolling:** a drag scrolls a tab's contents wherever it starts, and a
  flick carries on (`src/app/touch_scroll.h`).
- **Controls:**
  - a switch for each option, the whole row taking the tap;
  - "-  value  +" for the values;
  - buttons side by side for the choices;
  - each explanation folded to one line until tapped.
- **Layout:**
  - the title, Back and the tabs stay in place;
  - Advanced is a list of sections, each a screen of its own.
- **Hidden options:**
  - a PC's options (the window, the mouse, the display pacing, FSR, HDR,
    the keyboard) are not shown;
  - those of a wheel or a gamepad show only with one connected.

Android's back (the gesture or the key) is Esc in the game: it closes an
Advanced section, then the settings or an online screen, and pauses a race.
On Android 16 and later the system no longer sends the back key to an app,
so `MainActivity` registers an `OnBackInvokedCallback` that passes it to SDL
as `KEYCODE_BACK`.
