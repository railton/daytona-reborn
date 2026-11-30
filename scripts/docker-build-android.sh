#!/bin/sh
# Builds the Android APK (arm64) on Linux, in Docker (docker/android-build):
# the Gradle project in platform/mobile/android with the SDK, NDK and CMake it
# asks for. Run scripts/docker-build.sh first: this reuses the game's code it
# recompiled from your ROM set (build-daytona/gen). Result:
# platform/mobile/android/app/build/outputs/apk/debug/app-debug.apk. For you
# only: never share the build.
#   --install   then install it on the phone connected by USB (USB debugging
#               on) with adb, and start it
#   --logcat    then show the game's log from the phone (Ctrl+C to stop)
#   --bundle    put your roms/daytona.zip, cars/ and textures/hires.m2tex in
#               the APK (copied into the game's data at its first start): a
#               test build for your own phone only, never shared (rules 6, 22)
set -e
cd "$(dirname "$0")/.."
IMAGE=daytona-android-build
INSTALL=0; LOGCAT=0; BUNDLE=0
for a in "$@"; do
    case "$a" in
        --install) INSTALL=1 ;;
        --logcat) LOGCAT=1 ;;
        --bundle) BUNDLE=1 ;;
        *) echo "docker-build-android: unknown option $a" >&2; exit 2 ;;
    esac
done
if ! docker image inspect "$IMAGE" >/dev/null 2>&1; then
    docker build -t "$IMAGE" docker/android-build
fi
if [ ! -f build-daytona/gen/daytona/gen_table.cpp ]; then
    echo "docker-build-android: run scripts/docker-build.sh first (build-daytona/gen is the game recompiled from your ROM set)" >&2
    exit 1
fi
# Gradle's own downloads (the Android plugin and its libraries) and the debug
# signing key are kept in build-android/, so each build reuses them.
mkdir -p build-android/home
# The bundle: the files under build-android/bundle/bundle/ (the APK's assets
# bundle/...), with their list; rebuilt each time, so it follows the folders.
BUNDLE_ARG=
if [ "$BUNDLE" = 1 ]; then
    rm -rf "${PWD:?}/build-android/bundle"
    B=build-android/bundle/bundle
    mkdir -p "$B"
    [ -f roms/daytona.zip ] && mkdir -p "$B/roms" && cp roms/daytona.zip "$B/roms/"
    for c in cars/*/; do [ -f "$c/bodies.m2car" ] && mkdir -p "$B/cars" && cp -r "$c" "$B/cars/"; done
    [ -f cars/game-car.png ] && cp cars/game-car.png "$B/cars/"
    [ -f textures/hires.m2tex ] && mkdir -p "$B/textures" && cp textures/hires.m2tex "$B/textures/"
    (cd "$B" && find . -type f ! -name manifest.txt | sed 's|^\./||' | sort > manifest.txt)
    echo "docker-build-android: bundle: $(wc -l < "$B/manifest.txt") files, $(du -sh "$B" | cut -f1)"
    BUNDLE_ARG=-Pm2Bundle=/src/build-android/bundle
fi
# plugdev: the group that may open a phone's USB node (udev)
PLUGDEV=$(getent group plugdev | cut -d: -f3)
# the commit shown in the game (cmake/app_version.cmake): read here, where git sees the repository
# (a worktree's own .git points outside the folder the container mounts); "+changes" with edits
COMMIT=$(git rev-parse --short=7 HEAD 2>/dev/null || true)
[ -n "$COMMIT" ] && [ -n "$(git status --porcelain --untracked-files=no 2>/dev/null)" ] && COMMIT="$COMMIT+changes"
RUN="docker run --rm -u $(id -u):$(id -g) ${PLUGDEV:+--group-add $PLUGDEV} ${COMMIT:+-e DAYTONA_COMMIT=$COMMIT} -e HOME=/src/build-android/home -e ANDROID_USER_HOME=/src/build-android/home/.android -e GRADLE_USER_HOME=/src/build-android/home/gradle -v $PWD:/src -w /src"
$RUN "$IMAGE" sh -c 'cd platform/mobile/android && gradle --no-daemon -q :app:assembleDebug \
    -Pm2RomSet=daytona -Pm2GenRoot=/src/build-daytona/gen '"$BUNDLE_ARG"
APK=platform/mobile/android/app/build/outputs/apk/debug/app-debug.apk
echo
echo "Android build: $APK"
# adb runs in the container, reaching the phone through /dev/bus/usb; its key
# (build-android/home/.android) stays the same, so the phone asks to allow it once.
ADB="$RUN --device /dev/bus/usb $IMAGE adb"
if [ "$INSTALL" = 1 ]; then
    $ADB install -r "$APK"
    $ADB shell am start -n com.boucydesigns.daytona/.MainActivity
fi
if [ "$LOGCAT" = 1 ]; then
    $ADB logcat -s SDL SDL/APP SDL/GPU AndroidRuntime libc DEBUG daytona
fi
