#!/bin/bash
# Reproducible out-of-source Windows x64 cross-build for VarioQtDesktop.exe using local MXE.
set -euo pipefail

SCRIPT_DIR=$(CDPATH= cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
VREPO=$(CDPATH= cd -- "$SCRIPT_DIR/.." && pwd)
ONEX_ROOT=$(CDPATH= cd -- "$VREPO/../../.." && pwd)
MXE_ROOT="${MXE_ROOT:-$ONEX_ROOT/builds/win-toolchain/mxe}"
QMAKE_BIN="${WIN_QMAKE:-$MXE_ROOT/usr/x86_64-w64-mingw32.shared/qt5/bin/qmake}"
BUILD_DIR=${1:-"$ONEX_ROOT/builds/sim-w2/windows-build"}

if [[ ! -x "$QMAKE_BIN" ]]; then
    echo "Missing MXE qmake: $QMAKE_BIN" >&2
    exit 2
fi

export PATH="$MXE_ROOT/usr/bin:$PATH"
mkdir -p "$BUILD_DIR"
BUILD_DIR=$(CDPATH= cd -- "$BUILD_DIR" && pwd)

cd "$BUILD_DIR"
"$QMAKE_BIN" "$VREPO/VarioQt_Desktop.pro"
make -j"$(nproc)"
cp -f "$BUILD_DIR/release/VarioQtDesktop.exe" "$BUILD_DIR/VarioQtDesktop.exe"
echo "Built Windows VarioQtDesktop.exe: $BUILD_DIR/VarioQtDesktop.exe"
