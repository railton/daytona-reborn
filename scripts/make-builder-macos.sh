#!/bin/bash
# The Daytona Builder for macOS: build-builder/Daytona-Builder-VERSION-macos.dmg,
# a disk image holding "Daytona Builder.app" and a link to Applications to drag
# it onto (Apple Silicon and Intel in one), with the
# game's source pack in its Contents/Resources. Runs on a Mac (the GitHub
# workflow .github/workflows/builder-macos.yml runs it on macos-15-intel): the app
# cannot be made from Linux, it needs Apple's SDK.
#
#   bash scripts/make-builder-macos.sh
#
# Needs Apple's command line tools, CMake, Ninja and Python 3 (the workflow:
# the runner's, with brew's Ninja). Like scripts/make-builder.sh, nothing in
# it comes from a ROM set (rules.md 22). The app is signed ad hoc only (no
# Apple Developer ID): the first time, macOS asks to allow it in System
# Settings > Privacy & Security.
set -euo pipefail
cd "$(dirname "$0")/.."
[ "$(uname -s)" = Darwin ] || { echo "make-builder-macos: run this on a Mac (or through the GitHub workflow)" >&2; exit 1; }

VERSION=$(cat VERSION)
out=build-builder
build=$out/macos
mkdir -p "$out"

python3 scripts/setup.py --no-build # the pinned libraries in extern/ (SDL 3 patched)

cmake -S . -B "$build" -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64" -DCMAKE_OSX_DEPLOYMENT_TARGET=11.0
cmake --build "$build" --target daytona-builder test_builder
"$build/test_builder"

pack=$out/daytona-source-macos.tar.xz
python3 scripts/make_source_pack.py "$pack"

app="$out/Daytona Builder.app"
rm -rf "${app:?}"
mkdir -p "$app/Contents/MacOS" "$app/Contents/Resources"
cp "$build/daytona-builder" "$app/Contents/MacOS/daytona-builder"
cp "$pack" "$app/Contents/Resources/daytona-source.tar.xz"

# the icon, from the Linux one (512 x 512)
iconset=$build/daytona.iconset
rm -rf "${iconset:?}"
mkdir -p "$iconset"
for s in 16 32 128 256 512; do
    sips -z $s $s platform/linux/daytona.png --out "$iconset/icon_${s}x${s}.png" >/dev/null
    sips -z $((s * 2)) $((s * 2)) platform/linux/daytona.png --out "$iconset/icon_${s}x${s}@2x.png" >/dev/null
done
iconutil -c icns "$iconset" -o "$app/Contents/Resources/daytona.icns"

cat >"$app/Contents/Info.plist" <<PLIST
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
    <key>CFBundleExecutable</key><string>daytona-builder</string>
    <key>CFBundleIdentifier</key><string>org.daytonareborn.builder</string>
    <key>CFBundleName</key><string>Daytona Builder</string>
    <key>CFBundleDisplayName</key><string>Daytona Reborn Builder</string>
    <key>CFBundleIconFile</key><string>daytona</string>
    <key>CFBundlePackageType</key><string>APPL</string>
    <key>CFBundleShortVersionString</key><string>$VERSION</string>
    <key>CFBundleVersion</key><string>$VERSION</string>
    <key>LSMinimumSystemVersion</key><string>11.0</string>
    <key>NSHighResolutionCapable</key><true/>
</dict>
</plist>
PLIST

codesign --force --deep --sign - "$app"
codesign --verify --deep --strict "$app"
lipo -info "$app/Contents/MacOS/daytona-builder"

# the disk image: the app beside a link to Applications (drag one onto the other)
stage=$build/dmg
rm -rf "${stage:?}"
mkdir -p "$stage"
ditto "$app" "$stage/Daytona Builder.app"
ln -s /Applications "$stage/Applications"
dmg=$out/Daytona-Builder-$VERSION-macos.dmg
rm -f "$dmg"
hdiutil create -volname "Daytona Builder" -srcfolder "$stage" -fs HFS+ -format UDZO -ov "$dmg"
hdiutil verify "$dmg"
ls -l "$dmg"
