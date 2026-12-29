#!/usr/bin/env bash
# Build on Debian 13 x86-64. No root and no network required.
set -euo pipefail
cd "$(dirname "$0")/.."
[[ $(uname -m) == x86_64 ]]
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
export LC_ALL=C.UTF-8
umask 022
name=switchlink-bridge
summary='Connect SwitchLink to Steam Remote Play over the Internet'
cmake -S . -B build-linux -G Ninja -DCMAKE_BUILD_TYPE=Release "$@"
cmake --build build-linux -j4
ctest --test-dir build-linux --output-on-failure
version=$(<build-linux/bridge-version.txt)
: "${version:?Missing project version}"
# Debian and RPM sort ~alpha before the final release. Arch uses a letter suffix.
native=${version/-/\~}
arch=${version/-/}
out="$work/release"
mkdir "$out"
stage="$work/stage"
cmake --install build-linux --strip --prefix "$stage/usr"
bin="$stage/usr/bin/$name"
if ldd "$bin" | grep -Eq 'libmbed|not found'; then
    echo 'Need static Mbed TLS and system Qt 6' >&2
    exit 1
fi
license="$stage/usr/share/licenses/$name"
mkdir -p "$license"
cp /usr/share/doc/libmbedtls-dev/copyright "$license/mbedtls"
cp /usr/share/common-licenses/Apache-2.0 "$license/"
desktop-file-validate "$stage/usr/share/applications/$name.desktop"
python3 -B - "$stage" "$out/$name-$native-1.x86_64.rpm" "$name" "$native" "$summary" <<'PY'
import sys
from pathlib import Path
sys.path.insert(0, 'packaging')
import rpm
rpm.build(Path(sys.argv[1]),Path(sys.argv[2]),*sys.argv[3:])
PY
mkdir "$stage/DEBIAN"
cat > "$stage/DEBIAN/control" <<DEB
Package: $name
Version: $native-1
Architecture: amd64
Section: games
Priority: optional
Maintainer: SwitchLink Bridge contributors
Depends: libc6 (>= 2.34), libstdc++6, libgcc-s1, libqt6core6t64 (>= 6.8), libqt6gui6, libqt6widgets6, libqt6network6, libqt6dbus6, libxcb1, qt6-qpa-plugins, qt6-wayland, libssl3t64, ca-certificates
Description: $summary
DEB
dpkg-deb --build --root-owner-group "$stage" "$out/${name}_${native}-1_amd64.deb"
rm -r "$stage/DEBIAN"
cat > "$stage/.PKGINFO" <<ARCH
pkgname = $name
pkgbase = $name
pkgver = $arch-1
pkgdesc = $summary
builddate = $(date +%s)
packager = SwitchLink Bridge contributors
size = $(du -sb "$stage/usr" | cut -f1)
arch = x86_64
license = LicenseRef-Unspecified
depend = glibc>=2.34
depend = gcc-libs
depend = qt6-base>=6.8
depend = qt6-wayland
depend = libxcb
depend = ca-certificates
depend = openssl
ARCH
(
    cd "$stage"
    bsdtar --format=mtree --options='!all,use-set,type,uid,gid,mode,time,size,md5,sha256,link' --uid 0 --gid 0 -cf - .PKGINFO usr | gzip -n > .MTREE
    bsdtar --uid 0 --gid 0 --uname root --gname root -cf - .PKGINFO .MTREE usr | zstd -q -f -o "$out/$name-$arch-1-x86_64.pkg.tar.zst"
    rm .PKGINFO .MTREE
)
runtime="${APPIMAGE_RUNTIME:-../switchlink/build-switch/installer/runtime-x86_64}"
if [[ ! -f "$runtime" ]]; then
    echo 'Set APPIMAGE_RUNTIME to an AppImage type 2 runtime-x86_64 file.' >&2
    exit 1
fi
plugins=$(qtpaths6 --plugin-dir)
mkdir -p "$stage/usr/lib" "$stage/usr/plugins/platforms"
for group in tls wayland-shell-integration wayland-graphics-integration-client wayland-decoration-client xcbglintegrations; do
    cp -r "$plugins/$group" "$stage/usr/plugins/"
done
cp "$plugins"/platforms/libq{wayland*,xcb,offscreen}.so "$stage/usr/plugins/platforms/"
printf '[Paths]\nPrefix=..\nPlugins=plugins\n' > "$stage/usr/bin/qt.conf"
cp "$stage/usr/share/applications/$name.desktop" "$stage"
cp assets/icon.png "$stage/$name.png"
ln -s "$name.png" "$stage/.DirIcon"
cp /usr/share/common-licenses/{LGPL-3,GPL-3} "$license"
# Keep host GPU drivers, libc and display servers. Ship matching Qt, TLS and XCB helpers.
ldd "$bin" "$stage"/usr/plugins/*/*.so | awk '/=> \// {print $1,$3}' | sort -u > "$work/libs"
while read -r soname path; do
    case "$soname" in
        libQt6*|libicu*|libb2.*|libmd4c*|libdouble-conversion*|libpcre2-16*|libproxy.*|libxcb-*|libxkbcommon-x11*|libgssapi*|libkrb5*|libk5crypto*|libkeyutils*|libcom_err*|libbrotli*|libharfbuzz*|libgraphite2*|libssl.*|libcrypto.*)
            cp -L "$path" "$stage/usr/lib/$soname"
            pkg=$(dpkg-query -S "$(readlink -f "$path")" 2>/dev/null | head -1 | cut -d: -f1 || true)
            if [[ -n "$pkg" && -f "/usr/share/doc/$pkg/copyright" ]]; then
                cp "/usr/share/doc/$pkg/copyright" "$license/$pkg"
            fi
            ;;
    esac
done < "$work/libs"
cat > "$stage/AppRun" <<'RUN'
#!/bin/sh
base=$(dirname "$(readlink -f "$0")")/usr
export LD_LIBRARY_PATH="$base/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
export QT_PLUGIN_PATH="$base/plugins"
unset QT_QPA_PLATFORM_PLUGIN_PATH QT_QPA_PLATFORMTHEME QT_STYLE_OVERRIDE
exec "$base/bin/switchlink-bridge" "$@"
RUN
chmod +x "$stage/AppRun"
QT_QPA_PLATFORM=offscreen "$stage/AppRun" --self-test
mksquashfs "$stage" "$work/payload" -root-owned -noappend -comp gzip -no-progress -processors 4 >/dev/null
app="$out/SwitchLink-Bridge-$version-x86_64.AppImage"
cat "$runtime" "$work/payload" > "$app"
chmod +x "$app"
python3 packaging/publish.py "$out" dist
ls -lh dist
