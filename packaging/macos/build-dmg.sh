#!/bin/sh
# Builds a universal disk image with the three programs. Needs qmake (Qt 6) on the PATH. Result in dist/.
# The apps are signed ad hoc only and not notarized.
set -eu
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
VERSION=${VERSION:-0.0.0}
BUILD=$ROOT/build-macos

rm -rf "$BUILD"
mkdir -p "$BUILD/obj" "$BUILD/dmg" "$BUILD/icon.iconset" "$ROOT/dist"

for size in 16 32 128 256 512; do
    for scale in 1 2; do
        px=$((size * scale))
        name=icon_${size}x${size}
        [ $scale = 2 ] && name=$name@2x
        sips -s format png -z $px $px "$ROOT/share/icons/stitchly2d.png" --out "$BUILD/icon.iconset/$name.png" >/dev/null
    done
done
iconutil -c icns "$BUILD/icon.iconset" -o "$ROOT/share/icons/stitchly2d.icns"

"$ROOT/packaging/build-xerces.sh" "$BUILD/xerces"
export CPATH="$BUILD/xerces/include"
export LIBRARY_PATH="$BUILD/xerces/lib"

cd "$BUILD/obj"
qmake "$ROOT/Stitchly2D.pro" CONFIG+=release CONFIG+=noTests
make -j"$(sysctl -n hw.logicalcpu)"

plugins=$(qmake -query QT_INSTALL_PLUGINS)
for pair in stitchly2d:Stitchly2D guider:Guider yarnbox:Yarnbox; do
    target=${pair%:*}
    app=$BUILD/dmg/${pair#*:}.app
    cp -R "$BUILD/obj/src/app/$target/bin/$target.app" "$app"
    # offscreen is needed for --cli, which runs without a display
    mkdir -p "$app/Contents/PlugIns/platforms"
    cp "$plugins/platforms/libqoffscreen.dylib" "$app/Contents/PlugIns/platforms/"
    macdeployqt "$app" -libpath="$BUILD/xerces/lib" \
        -executable="$app/Contents/PlugIns/platforms/libqoffscreen.dylib"
    codesign --force --deep --sign - "$app"
done

ln -s /Applications "$BUILD/dmg/Applications"
hdiutil create -volname Stitchly2D -srcfolder "$BUILD/dmg" -ov -format UDZO \
    "$ROOT/dist/Stitchly2D-${VERSION}-macos-universal.dmg"
