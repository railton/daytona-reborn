#!/bin/sh
# The Daytona Builder, the two files a release carries (rules.md 22, 23):
#   build-builder/Daytona-Builder-VERSION-windows.exe
#   build-builder/Daytona-Builder-VERSION-x86_64.AppImage
# Each is the builder (src/builder) with the game's source pack inside it
# (scripts/make_source_pack.py): no ROM set, nothing derived from one. On
# the player's machine it downloads the compilers and builds the game from
# their own ROM set. Docker only: nothing installed on the host.
#   scripts/make-builder.sh [--linux-only | --windows-only]
set -eu
cd "$(dirname "$0")/.."
ROOT=$PWD
OUT=build-builder
WHICH=both
for a in "$@"; do
    case "$a" in
        --linux-only) WHICH=linux ;;
        --windows-only) WHICH=windows ;;
        *) echo "make-builder: unknown option $a" >&2; exit 2 ;;
    esac
done
VERSION=$(tr -d '[:space:]' < VERSION)
COMMIT=$(git rev-parse --short=7 HEAD 2>/dev/null || echo unknown)
[ -n "$(git status --porcelain --untracked-files=no 2>/dev/null)" ] && COMMIT="$COMMIT+changes"
mkdir -p "$OUT"
for img in builder-linux:daytona-builder-linux windows-cross:daytona-windows-cross appimage:daytona-appimage; do
    dir=${img%%:*}; tag=${img##*:}
    docker image inspect "$tag" >/dev/null 2>&1 || docker build -q -t "$tag" "docker/$dir" >/dev/null
done
RUN="docker run --rm -u $(id -u):$(id -g) -e HOME=/tmp -e DAYTONA_COMMIT=$COMMIT -v $ROOT:/src -w /src"

# Linux: SDL 3 static (the pack's prebuilt copy, and the builder's own),
# the builder, and both source packs (the Windows one without the prebuilt SDL).
$RUN daytona-builder-linux sh -c '
    set -e
    if [ ! -f build-builder/sdl3-linux/lib/libSDL3.a ]; then
        cmake -S extern/sdl3 -B build-builder/sdl3-linux-build -G Ninja -DCMAKE_BUILD_TYPE=Release \
            -DSDL_STATIC=ON -DSDL_SHARED=OFF -DSDL_TEST_LIBRARY=OFF -DSDL_EXAMPLES=OFF \
            -DCMAKE_POSITION_INDEPENDENT_CODE=ON -DCMAKE_INSTALL_PREFIX=/src/build-builder/sdl3-linux >/dev/null
        cmake --build build-builder/sdl3-linux-build >/dev/null
        cmake --install build-builder/sdl3-linux-build >/dev/null
    fi
    if [ "'"$WHICH"'" != windows ]; then
        cmake -S . -B build-builder/linux -G Ninja -DCMAKE_BUILD_TYPE=Release -DM2_SDL3_PREBUILT=/src/build-builder/sdl3-linux >/dev/null
        cmake --build build-builder/linux --target daytona-builder
        python3 scripts/make_source_pack.py build-builder/daytona-source-linux.tar.xz --prebuilt-sdl build-builder/sdl3-linux
    fi
    if [ "'"$WHICH"'" != linux ]; then
        python3 scripts/make_source_pack.py build-builder/daytona-source-windows.tar.xz
    fi'

if [ "$WHICH" != windows ]; then
    # the AppImage: the builder and its pack (share/daytona-builder/), packed by appimagetool in a container
    tools="$OUT/appimage-tools"
    mkdir -p "$tools"
    fetch() { # URL FILE SHA256
        if [ ! -f "$2" ] || ! echo "$3  $2" | sha256sum -c --quiet - 2>/dev/null; then
            curl -fsSL --retry 3 -o "$2.part" "$1"
            echo "$3  $2.part" | sha256sum -c --quiet -
            mv "$2.part" "$2"
        fi
    }
    fetch https://github.com/AppImage/appimagetool/releases/download/1.9.1/appimagetool-x86_64.AppImage \
        "$tools/appimagetool" ed4ce84f0d9caff66f50bcca6ff6f35aae54ce8135408b3fa33abfc3cb384eb0
    fetch https://github.com/AppImage/type2-runtime/releases/download/20251108/runtime-x86_64 \
        "$tools/runtime-x86_64" 2fca8b443c92510f1483a883f60061ad09b46b978b2631c807cd873a47ec260d
    chmod +x "$tools/appimagetool"
    appdir="$OUT/AppDir"
    rm -rf "${appdir:?}"
    mkdir -p "$appdir/usr/bin" "$appdir/usr/share/daytona-builder"
    cp "$OUT/linux/daytona-builder" "$appdir/usr/bin/"
    cp "$OUT/daytona-source-linux.tar.xz" "$appdir/usr/share/daytona-builder/daytona-source.tar.xz"
    cp platform/linux/daytona.png "$appdir/daytona-builder.png"
    cat > "$appdir/daytona-builder.desktop" <<'EOF'
[Desktop Entry]
Type=Application
Name=Daytona Reborn Builder
Comment=Builds Daytona Reborn from your own ROM set
Exec=daytona-builder
Icon=daytona-builder
Categories=Game;
Terminal=false
EOF
    cat > "$appdir/AppRun" <<'EOF'
#!/bin/sh
here=$(dirname "$(readlink -f "$0")")
exec "$here/usr/bin/daytona-builder" "$@"
EOF
    chmod +x "$appdir/AppRun"
    appimage="Daytona-Builder-$VERSION-x86_64.AppImage"
    docker run --rm -u "$(id -u):$(id -g)" -e HOME=/tmp -e APPIMAGE_EXTRACT_AND_RUN=1 -e ARCH=x86_64 \
        -v "$ROOT/$OUT:/b" -w /tmp daytona-appimage \
        /b/appimage-tools/appimagetool --runtime-file /b/appimage-tools/runtime-x86_64 -n /b/AppDir "/b/$appimage" >/dev/null
    rm -rf "${appdir:?}"
    ls -la "$OUT/$appimage"
fi

if [ "$WHICH" != linux ]; then
    # Windows: cross-compiled with llvm-mingw, the pack appended with its trailer (builder/desktop.h)
    $RUN daytona-windows-cross sh -c '
        set -e
        cmake -S . -B build-builder/windows -G Ninja -DCMAKE_BUILD_TYPE=Release \
            -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/llvm-mingw-cross.cmake >/dev/null
        cmake --build build-builder/windows --target daytona-builder'
    exe="Daytona-Builder-$VERSION-windows.exe"
    $RUN daytona-builder-linux python3 -c '
import shutil, struct, sys
exe, pack, out = sys.argv[1:4]
shutil.copyfile(exe, out)
with open(out, "ab") as o, open(pack, "rb") as p:
    offset = o.tell()
    shutil.copyfileobj(p, o)
    size = o.tell() - offset
    o.write(struct.pack("<8sQQ8s", b"DTNSRC01", offset, size, b"DTNSRC01"))
' "$OUT/windows/daytona-builder.exe" "$OUT/daytona-source-windows.tar.xz" "$OUT/$exe"
    ls -la "$OUT/$exe"
fi
