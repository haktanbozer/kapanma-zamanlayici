#!/bin/sh
# Kullanım: make_linux.sh <derlenmiş program> <çıktı klasörü>
set -e
HERE=$(cd "$(dirname "$0")" && pwd); OUT=$(cd "$2" && pwd); N=kapanma-zamanlayici; V=1.0.0
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
D="$T/deb"; chmod 755 "$T"
install -Dm755 "$1" "$D/usr/bin/$N"
install -Dm644 "$HERE/$N.desktop" "$D/usr/share/applications/$N.desktop"
install -Dm644 "$HERE/icon.png" "$D/usr/share/icons/hicolor/256x256/apps/$N.png"
mkdir -p "$D/DEBIAN" "$T/$N"
cat > "$D/DEBIAN/control" <<C
Package: $N
Version: $V
Architecture: amd64
Maintainer: Kapanma Zamanlayici <noreply@localhost>
Section: utils
Priority: optional
Depends: libc6 (>= 2.17), libx11-6, libxext6, libxft2, libxinerama1, libxcursor1, libxfixes3, libxrender1, libfontconfig1, libsm6, libice6, libdbus-1-3
Description: Bilgisayari belirlenen sure sonunda kapatir
C
dpkg-deb --root-owner-group -Zxz --build "$D" "$OUT/${N}_${V}_amd64.deb"
cp "$1" "$HERE/$N.desktop" "$HERE/icon.png" "$T/$N/"
tar -C "$T" --owner=0 --group=0 -czf "$OUT/$N-$V-linux-x86_64.tar.gz" "$N"
