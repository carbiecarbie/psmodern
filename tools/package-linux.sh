#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Builds PSModern as an x86_64 Linux AppImage and packages it, with its
# readme and licenses, as PSModern-<version>-linux-x86_64.tar.gz.
#
# SDL2 2.32.10 (the version pinned in docs/dependencies.md) is downloaded,
# checked against its SHA-256 and built as a static library whose video and
# sound backends (Wayland, X11, KMS/DRM, PipeWire, PulseAudio, ALSA) are
# loaded at run time from the system, like SDL's own shared build does. The
# C++ runtime is linked statically and libcurl is loaded only for the SMS
# Power! download, so the program needs nothing beyond glibc. The oldest
# glibc it runs on is that of the build machine; build on the oldest
# distribution you want to support (CI uses Ubuntu 22.04, glibc 2.35).
#
# Usage: [PSMODERN_ICON=<square icon.png>] tools/package-linux.sh <output-dir>
#   <output-dir> must be outside the repository; it receives the SDL2 build,
#   the PSModern build, the AppImage and the tarball. No art is committed to
#   the repository: without PSMODERN_ICON a plain generated placeholder is
#   used as the AppImage icon.
# Needs a C/C++ compiler, cmake, ninja, curl, python3, file, and the X11,
#   Wayland, xkbcommon, libdecor, PipeWire, PulseAudio, ALSA, D-Bus, IBus and
#   udev development headers so SDL can build those backends. On
#   Debian/Ubuntu: apt install build-essential cmake ninja-build curl python3
#   file libx11-dev libxext-dev libxrandr-dev libxcursor-dev libxi-dev
#   libxfixes-dev libxss-dev libwayland-dev libxkbcommon-dev libdecor-0-dev
#   libegl-dev libgles-dev libdrm-dev libgbm-dev libpipewire-0.3-dev
#   libpulse-dev libasound2-dev libdbus-1-dev libibus-1.0-dev libudev-dev
set -eu

[ $# -eq 1 ] || { echo "Usage: $0 <output-dir>" >&2; exit 2; }
repo=$(cd "$(dirname "$0")/.." && pwd)
mkdir -p "$1"
out=$(cd "$1" && pwd)
case "$out/" in "$repo"/*) echo "Output folder must be outside the repository." >&2; exit 2;; esac
[ "$(uname -m)" = x86_64 ] || { echo "This script builds the x86_64 AppImage on x86_64 Linux." >&2; exit 2; }

sdl_version=2.32.10
sdl_sha256=5f5993c530f084535c65a6879e9b26ad441169b3e25d789d83287040a9ca5165
# appimagetool (AppImage project), checked against the SHA-256 below when
# downloaded; PSMODERN_APPIMAGETOOL_SHA256 overrides it.
# PSMODERN_APPIMAGETOOL=<path> uses one you already have, unchecked.
appimagetool_url=https://github.com/AppImage/appimagetool/releases/download/1.9.1/appimagetool-x86_64.AppImage
appimagetool_sha256=${PSMODERN_APPIMAGETOOL_SHA256:-ed4ce84f0d9caff66f50bcca6ff6f35aae54ce8135408b3fa33abfc3cb384eb0}
# The runtime at the head of the AppImage. Without --runtime-file appimagetool
# fetches whatever is newest, so a fixed release is downloaded and checked.
runtime_version=20251108
runtime_url=https://github.com/AppImage/type2-runtime/releases/download/$runtime_version/runtime-x86_64
runtime_sha256=2fca8b443c92510f1483a883f60061ad09b46b978b2631c807cd873a47ec260d

version=$(sed -n 's/^project(PSModern VERSION \([0-9.]*\).*/\1/p' "$repo/CMakeLists.txt")
[ -n "$version" ] || { echo "Cannot read the version from CMakeLists.txt." >&2; exit 1; }
head=$(git -C "$repo" rev-parse HEAD)
suffix=""
[ -z "$(git -C "$repo" status --porcelain)" ] || suffix="-dirty"
name="PSModern-$version$suffix-linux-x86_64"
tarball_out="$out/$name.tar.gz"
appimage_out="$out/$name.AppImage"
for file in "$tarball_out" "$appimage_out"; do
    [ ! -e "$file" ] || { echo "Refusing to overwrite $file" >&2; exit 1; }
done

# 1. SDL2, static, backends loaded at run time.
sdl_prefix="$out/sdl2-$sdl_version-linux"
if [ ! -f "$sdl_prefix/lib/libSDL2.a" ]; then
    archive="$out/SDL2-$sdl_version.tar.gz"
    # libsdl.org is the canonical source; GitHub carries the identical file.
    [ -f "$archive" ] || curl -fsSL -o "$archive" "https://www.libsdl.org/release/SDL2-$sdl_version.tar.gz" \
        || curl -fsSL -o "$archive" "https://github.com/libsdl-org/SDL/releases/download/release-$sdl_version/SDL2-$sdl_version.tar.gz"
    echo "$sdl_sha256  $archive" | sha256sum -c - >/dev/null || { echo "SDL2 archive SHA-256 mismatch." >&2; exit 1; }
    rm -rf "$out/SDL2-$sdl_version" "$out/sdl2-build"
    tar -xzf "$archive" -C "$out"
    cmake -S "$out/SDL2-$sdl_version" -B "$out/sdl2-build" -G Ninja -DCMAKE_BUILD_TYPE=Release \
        -DSDL_SHARED=OFF -DSDL_STATIC=ON -DSDL_STATIC_PIC=ON -DSDL_TEST=OFF \
        -DSDL_X11=ON -DSDL_X11_SHARED=ON -DSDL_WAYLAND=ON -DSDL_WAYLAND_SHARED=ON \
        -DSDL_WAYLAND_LIBDECOR=ON -DSDL_WAYLAND_LIBDECOR_SHARED=ON -DSDL_KMSDRM=ON -DSDL_KMSDRM_SHARED=ON \
        -DSDL_PIPEWIRE=ON -DSDL_PIPEWIRE_SHARED=ON -DSDL_PULSEAUDIO=ON -DSDL_PULSEAUDIO_SHARED=ON \
        -DSDL_ALSA=ON -DSDL_ALSA_SHARED=ON -DSDL_JACK=OFF -DSDL_SNDIO=OFF -DSDL_LIBSAMPLERATE=OFF \
        -DSDL_HIDAPI_LIBUSB=OFF -DSDL_RPATH=OFF -DCMAKE_INSTALL_PREFIX="$sdl_prefix"
    cmake --build "$out/sdl2-build"
    cmake --install "$out/sdl2-build"
fi
# Every backend must be built, and loaded at run time rather than linked.
sdl_config=$(find "$sdl_prefix/include" -name 'SDL_config*.h' -exec cat {} +)
for macro in SDL_VIDEO_DRIVER_WAYLAND_DYNAMIC SDL_VIDEO_DRIVER_WAYLAND_DYNAMIC_LIBDECOR SDL_VIDEO_DRIVER_X11_DYNAMIC \
    SDL_VIDEO_DRIVER_KMSDRM_DYNAMIC SDL_AUDIO_DRIVER_PIPEWIRE_DYNAMIC SDL_AUDIO_DRIVER_PULSEAUDIO_DYNAMIC \
    SDL_AUDIO_DRIVER_ALSA_DYNAMIC; do
    printf '%s\n' "$sdl_config" | grep -q "#define $macro \"" \
        || { echo "SDL2 lacks $macro: install that backend's development headers, delete $sdl_prefix and retry." >&2; exit 1; }
done

# 2. PSModern, game target only; C++ runtime inside the program.
build="$out/build-linux-x86_64"
cmake -S "$repo" -B "$build" -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo \
    -DCMAKE_PREFIX_PATH="$sdl_prefix" -DPSMODERN_ROM_TESTS=OFF -DBUILD_TESTING=OFF \
    -DCMAKE_EXE_LINKER_FLAGS="-static-libstdc++ -static-libgcc -Wl,--as-needed"
cmake --build "$build" --target psmodern

# 3. Stage in a fresh temporary folder: the AppDir, then the tarball contents.
work=$(mktemp -d "$out/.package.XXXXXX")
trap 'rm -rf "$work"' EXIT
appdir="$work/PSModern.AppDir"
mkdir -p "$appdir/usr/bin" "$appdir/usr/share/applications" "$appdir/usr/share/icons/hicolor/256x256/apps" \
    "$appdir/usr/share/metainfo" "$appdir/usr/share/doc/psmodern/licenses"
exe="$appdir/usr/bin/psmodern"
cp "$build/psmodern" "$exe"
strip --strip-unneeded "$exe"

reported=$("$exe" --version)
[ "$reported" = "PSModern $version" ] || { echo "The program reported: $reported" >&2; exit 1; }
echo "$reported"
# Only glibc's own libraries may be needed; everything else is inside or loaded on demand.
needed=$(readelf -d "$exe" | sed -n 's/.*(NEEDED).*\[\(.*\)\]/\1/p')
for lib in $needed; do
    case "$lib" in
    libc.so.6|libm.so.6|libdl.so.2|libpthread.so.0|librt.so.1|ld-linux-x86-64.so.2) ;;
    *) echo "The program links $lib, which is not part of glibc." >&2; exit 1;;
    esac
done
glibc=$(objdump -T "$exe" | sed -n 's/.*GLIBC_\([0-9.]*\).*/\1/p' | sort -t. -k1,1n -k2,2n -k3,3n -u | tail -1)
echo "Needs glibc $glibc or newer; links: $(printf '%s ' $needed)"

if [ -n "${PSMODERN_ICON:-}" ]; then
    [ -f "$PSMODERN_ICON" ] || { echo "Icon not found: $PSMODERN_ICON" >&2; exit 1; }
    cp "$PSMODERN_ICON" "$appdir/psmodern.png"
    echo "Icon: $PSMODERN_ICON"
else
    # A plain placeholder (no art is committed): a blue square, lighter frame.
    python3 - "$appdir/psmodern.png" <<'EOF'
import struct, sys, zlib
size = 256
rows = []
for y in range(size):
    row = bytearray([0])
    for x in range(size):
        edge = min(x, y, size - 1 - x, size - 1 - y)
        row += bytes((40, 70, 160) if edge >= 24 else (120, 160, 230) if edge >= 12 else (20, 30, 70))
    rows.append(bytes(row))
def chunk(kind, data):
    return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data) & 0xffffffff)
png = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", size, size, 8, 2, 0, 0, 0)) \
    + chunk(b"IDAT", zlib.compress(b"".join(rows), 9)) + chunk(b"IEND", b"")
open(sys.argv[1], "wb").write(png)
EOF
fi
cp "$appdir/psmodern.png" "$appdir/usr/share/icons/hicolor/256x256/apps/psmodern.png"
ln -s psmodern.png "$appdir/.DirIcon"

cat >"$appdir/psmodern.desktop" <<'EOF'
[Desktop Entry]
Type=Application
Name=PSModern
GenericName=Phantasy Star reimplementation
Comment=Phantasy Star (Sega Master System), rebuilt in C++, played from your own cartridge dump
Exec=psmodern %f
Icon=psmodern
Terminal=false
Categories=Game;RolePlaying;
Keywords=Phantasy Star;Master System;RPG;
MimeType=application/x-sms-rom;
EOF
cp "$appdir/psmodern.desktop" "$appdir/usr/share/applications/psmodern.desktop"
cat >"$appdir/usr/share/metainfo/psmodern.appdata.xml" <<EOF
<?xml version="1.0" encoding="UTF-8"?>
<component type="desktop-application">
  <id>psmodern</id>
  <metadata_license>CC0-1.0</metadata_license>
  <project_license>GPL-3.0-or-later</project_license>
  <name>PSModern</name>
  <summary>Phantasy Star (Sega Master System), rebuilt in C++</summary>
  <description>
    <p>An unofficial, open-source C++ reimplementation of Phantasy Star. Graphics, maps, text and music are read from your own cartridge dump; no game data is included.</p>
  </description>
  <launchable type="desktop-id">psmodern.desktop</launchable>
  <url type="homepage">https://github.com/carbiecarbie/psmodern</url>
  <releases><release version="$version"/></releases>
  <content_rating type="oars-1.1"/>
</component>
EOF
cat >"$appdir/AppRun" <<'EOF'
#!/bin/sh
here=$(dirname "$(readlink -f "$0")")
exec "$here/usr/bin/psmodern" "$@"
EOF
chmod +x "$appdir/AppRun"

stage="$work/$name"
mkdir -p "$stage/licenses"
cp "$repo/LICENSE" "$stage/LICENSE.txt"
tar -xzOf "$out/SDL2-$sdl_version.tar.gz" "SDL2-$sdl_version/LICENSE.txt" >"$stage/licenses/SDL2.txt"
cp "$repo/third_party/miniz/LICENSE" "$stage/licenses/miniz.txt"
cp "$repo/third_party/nuked-opll/LICENSE" "$stage/licenses/Nuked-OPLL.txt"
cp "$repo/tools/release/README-Linux.txt" "$stage/README.txt"
cat >"$stage/THIRD-PARTY.txt" <<EOF
PSModern $version - third-party notices (Linux x86_64 AppImage)

PSModern is free software under the GNU General Public License version 3 or
later (LICENSE.txt).

Corresponding source:
  PSModern  https://github.com/carbiecarbie/psmodern/tree/$head (commit $head$suffix)

Credit (not shipped):
  redcode/Z80, a Z80 CPU core (LGPL-3.0-or-later, https://github.com/redcode/Z80),
  is the reference PSModern's tests compare the C++ code against, instruction
  by instruction. The program contains none of its code.

Built into the program:
  Nuked-OPLL, Yamaha YM2413 emulation, copyright (C) 2019-2023 Nuke.YKT.
  GPL version 2 or later (licenses/Nuked-OPLL.txt).
  https://github.com/nukeykt/Nuked-OPLL
  miniz 3.0.2, ZIP reader, MIT (licenses/miniz.txt).

  SDL $sdl_version, Simple DirectMedia Layer, zlib license (licenses/SDL2.txt),
  linked statically from https://www.libsdl.org/release/SDL2-$sdl_version.tar.gz
  (SHA-256 $sdl_sha256).

  The GNU C++ runtime (libstdc++ and libgcc), linked statically under the
  GCC Runtime Library Exception.

Loaded from the system when present: glibc, the display and sound libraries
(Wayland, X11, libdecor, PipeWire, PulseAudio, ALSA) and libcurl.

AppImage runtime (type 2) $runtime_version, MIT, https://github.com/AppImage/type2-runtime

No Phantasy Star data is included; bring your own cartridge dump.
EOF
cp "$stage/LICENSE.txt" "$stage/THIRD-PARTY.txt" "$appdir/usr/share/doc/psmodern/"
cp "$stage/licenses/"* "$appdir/usr/share/doc/psmodern/licenses/"

if find "$stage" "$appdir" -type f \( -iname '*.zip' -o -iname '*.pack' -o -iname '*.stage' -o -iname '*.yaml' -o -iname '*.asm' -o -iname '*.tbl' -o -iname '*.sms' \) | grep -q .; then
    echo "Unexpected translation source, cache or ROM in staged package" >&2
    exit 1
fi

# 4. The AppImage. appimagetool runs extracted, so FUSE is not needed here.
if [ -n "${PSMODERN_APPIMAGETOOL:-}" ]; then
    tool=$PSMODERN_APPIMAGETOOL
else
    tool="$out/appimagetool-x86_64.AppImage"
    [ -f "$tool" ] || curl -fsSL -o "$tool" "$appimagetool_url"
    echo "$appimagetool_sha256  $tool" | sha256sum -c - >/dev/null || { echo "appimagetool SHA-256 mismatch." >&2; exit 1; }
    chmod +x "$tool"
fi
runtime="$out/type2-runtime-$runtime_version"
[ -f "$runtime" ] || curl -fsSL -o "$runtime" "$runtime_url"
echo "$runtime_sha256  $runtime" | sha256sum -c - >/dev/null || { echo "AppImage runtime SHA-256 mismatch." >&2; exit 1; }
ARCH=x86_64 APPIMAGE_EXTRACT_AND_RUN=1 VERSION="$version$suffix" "$tool" --no-appstream --runtime-file "$runtime" "$appdir" "$stage/$name.AppImage"
appimage_version=$(APPIMAGE_EXTRACT_AND_RUN=1 "$stage/$name.AppImage" --version)
[ "$appimage_version" = "PSModern $version" ] || { echo "The AppImage reported: $appimage_version" >&2; exit 1; }

(cd "$work" && tar --owner=0 --group=0 --numeric-owner -czf "$tarball_out.partial" "$name")
mv "$tarball_out.partial" "$tarball_out"
cp "$stage/$name.AppImage" "$appimage_out"
echo "Package: $tarball_out"
echo "AppImage: $appimage_out"
echo "Built from commit $head$suffix"
