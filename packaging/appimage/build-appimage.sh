#!/bin/sh
# Builds the AppImage. Needs qmake (Qt 6), linuxdeploy and linuxdeploy-plugin-qt on the PATH. Result in dist/.
set -eu
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
VERSION=${VERSION:-0.0.0}
BUILD=$ROOT/build-appimage

rm -rf "$BUILD"
mkdir -p "$BUILD/obj" "$ROOT/dist"
cd "$BUILD/obj"
qmake "$ROOT/Stitchly2D.pro" PREFIX=/usr CONFIG+=release CONFIG+=noTests
make -j"$(nproc)"
make install INSTALL_ROOT="$BUILD/AppDir"

cd "$BUILD"
# offscreen is needed for --cli, which runs without a display
export EXTRA_PLATFORM_PLUGINS=libqoffscreen.so
export LDAI_OUTPUT="$ROOT/dist/Stitchly2D-${VERSION}-x86_64.AppImage"
export OUTPUT="$LDAI_OUTPUT"
linuxdeploy-x86_64.AppImage --appdir AppDir --plugin qt --output appimage \
    --desktop-file AppDir/usr/share/applications/stitchly2d.desktop \
    --custom-apprun "$ROOT/packaging/appimage/AppRun"
