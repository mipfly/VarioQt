#!/bin/bash
# Out-of-source build for the native Qt OneX Desktop Simulator (VarioQtDesktop).
set -euo pipefail

SCRIPT_DIR=$(CDPATH= cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
VREPO=$(CDPATH= cd -- "$SCRIPT_DIR/.." && pwd)
BUILD_DIR=${1:-"$VREPO/../build-desktop"}

mkdir -p "$BUILD_DIR"
BUILD_DIR=$(CDPATH= cd -- "$BUILD_DIR" && pwd)

cd "$BUILD_DIR"
qmake "$VREPO/VarioQt_Desktop.pro"
make -j"$(nproc)"
echo "Built VarioQtDesktop: $BUILD_DIR/VarioQtDesktop"
