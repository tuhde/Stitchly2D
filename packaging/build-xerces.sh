#!/bin/sh
# Builds Xerces-C from source for macOS (universal) and Windows, where no system package fits.
# Usage: packaging/build-xerces.sh <install prefix>
set -eu
PREFIX=${1:?usage: build-xerces.sh <install prefix>}
VERSION=3.3.0
SHA256=9555f1d06f82987fbb4658862705515740414fd34b4db6ad2ed76a2dc08d3bde

work=$(mktemp -d)
cd "$work"
curl -sSfLO "https://archive.apache.org/dist/xerces/c/3/sources/xerces-c-$VERSION.tar.gz"
if command -v sha256sum >/dev/null; then sum="sha256sum"; else sum="shasum -a 256"; fi
echo "$SHA256  xerces-c-$VERSION.tar.gz" | $sum -c -
tar xzf "xerces-c-$VERSION.tar.gz"

set -- -S "xerces-c-$VERSION" -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$PREFIX" \
    -DCMAKE_INSTALL_LIBDIR=lib -Dnetwork=OFF
if [ "$(uname)" = Darwin ]; then
    set -- "$@" "-DCMAKE_OSX_ARCHITECTURES=x86_64;arm64" -DCMAKE_INSTALL_NAME_DIR="$PREFIX/lib"
fi
cmake "$@"
cmake --build build --config Release --parallel
cmake --install build --config Release
