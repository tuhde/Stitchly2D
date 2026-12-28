#!/bin/sh
# Builds a .deb of all three programs for the distribution it runs on. Result in dist/.
# Usage: VERSION=1.2.3 SUFFIX=debian13 packaging/deb/build-deb.sh
set -eu
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
VERSION=${VERSION:-0.0.0}
SUFFIX=${SUFFIX:-local}
ARCH=$(dpkg --print-architecture)
BUILD=$ROOT/build-deb
STAGE=$BUILD/stage

rm -rf "$BUILD"
mkdir -p "$BUILD/obj" "$BUILD/shlibs/debian" "$STAGE/DEBIAN" "$ROOT/dist"
cd "$BUILD/obj"
qmake6 "$ROOT/Stitchly2D.pro" PREFIX=/usr CONFIG+=release CONFIG+=noTests
make -j"$(nproc)"
make install INSTALL_ROOT="$STAGE"
strip "$STAGE"/usr/bin/*
install -Dm644 "$ROOT/NOTICE" "$STAGE/usr/share/doc/stitchly2d/copyright"

# Library dependencies, as this distribution names them (dpkg-shlibdeps wants a debian/control to exist)
cd "$BUILD/shlibs"
printf 'Source: stitchly2d\n\nPackage: stitchly2d\nArchitecture: any\n' > debian/control
DEPENDS=$(dpkg-shlibdeps -O "$STAGE"/usr/bin/* | sed -n 's/^shlibs:Depends=//p')
test -n "$DEPENDS"

cat > "$STAGE/DEBIAN/control" <<EOF
Package: stitchly2d
Version: $VERSION
Architecture: $ARCH
Maintainer: tuhde <tuhde@users.noreply.github.com>
Section: graphics
Priority: optional
Installed-Size: $(du -sk "$STAGE/usr" | cut -f1)
Depends: $DEPENDS
Recommends: qt6-wayland
Homepage: https://github.com/tuhde/Stitchly2D
Description: Turns sewing patterns into knitting instructions
 Opens Seamly2D patterns and writes a stitch chart and instructions for every
 piece. Includes the knitting guide "guider" and the yarn inventory "yarnbox".
EOF
fakeroot dpkg-deb --build "$STAGE" "$ROOT/dist/stitchly2d_${VERSION}_${SUFFIX}_${ARCH}.deb"
