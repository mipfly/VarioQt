#!/bin/bash
# Build standalone OneX Simulator Linux x86_64 AppImage in an isolated output directory.
set -euo pipefail

SCRIPT_DIR=$(CDPATH= cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
VQT_DIR=$(CDPATH= cd -- "$SCRIPT_DIR/../.." && pwd)
VREPO_ROOT=$(CDPATH= cd -- "$VQT_DIR/.." && pwd)
ONEX_ROOT=$(CDPATH= cd -- "$VREPO_ROOT/../.." && pwd)

source "$SCRIPT_DIR/version.env"

OUT_DIR="${1:-$ONEX_ROOT/builds/sim7/appimage}"
TOOLS_DIR="${APPIMAGE_TOOLS_DIR:-$ONEX_ROOT/builds/sim7/tools}"
BUILD_DIR="${APPIMAGE_BUILD_DIR:-$OUT_DIR/desktop-build}"
APPDIR="${APPIMAGE_APPDIR:-$OUT_DIR/${APP_ID}.AppDir}"
ARTIFACT="$OUT_DIR/$APP_ARTIFACT"

LINUXDEPLOY="${LINUXDEPLOY:-$TOOLS_DIR/linuxdeploy-x86_64.AppImage}"
LINUXDEPLOY_QT="${LINUXDEPLOY_QT:-$TOOLS_DIR/linuxdeploy-plugin-qt-x86_64.AppImage}"
APPIMAGETOOL="${APPIMAGETOOL:-$TOOLS_DIR/appimagetool-x86_64.AppImage}"

for tool in "$LINUXDEPLOY" "$LINUXDEPLOY_QT" "$APPIMAGETOOL"; do
    if [[ ! -x "$tool" ]]; then
        echo "Missing executable packaging tool: $tool" >&2
        exit 2
    fi
done

mkdir -p "$OUT_DIR"
OUT_DIR=$(CDPATH= cd -- "$OUT_DIR" && pwd)

if [[ -n "${APPIMAGE_PREBUILT_BIN:-}" ]]; then
    if [[ ! -x "$APPIMAGE_PREBUILT_BIN" ]]; then
        echo "Missing prebuilt VarioQtDesktop: $APPIMAGE_PREBUILT_BIN" >&2
        exit 2
    fi
    echo "=== 1/4 Reusing prebuilt VarioQtDesktop ==="
    mkdir -p "$BUILD_DIR"
    cp -- "$APPIMAGE_PREBUILT_BIN" "$BUILD_DIR/VarioQtDesktop"
else
    echo "=== 1/4 Building VarioQtDesktop out-of-source ==="
    bash "$VQT_DIR/Desktop/sim_build.sh" "$BUILD_DIR"
fi

echo "=== 2/4 Staging AppDir ==="
rm -rf "$APPDIR"
mkdir -p "$APPDIR/usr/bin" "$APPDIR/usr/share/onex-simulator/rescpy/ui" \
         "$APPDIR/usr/share/applications" "$APPDIR/usr/share/icons/hicolor/256x256/apps"

cp -- "$BUILD_DIR/VarioQtDesktop" "$APPDIR/usr/bin/VarioQtDesktop"
chmod 755 "$APPDIR/usr/bin/VarioQtDesktop"

# Bundle required runtime resources (exclude historical airspace datasets, raw/igc logs, maps, hgt).
for asset in resources soundm languages ui; do
    cp -R -- "$VQT_DIR/rescpy/$asset" "$APPDIR/usr/share/onex-simulator/rescpy/$asset"
done
cp -- "$VQT_DIR/rescpy/changelog.txt" "$VQT_DIR/rescpy/defaultTask.mtk" \
    "$APPDIR/usr/share/onex-simulator/rescpy/"

# Bundle permanent test.xml and testrbw.xml UI profiles if present in onex-tests.
UI_FIXTURES="$ONEX_ROOT/repositories/onex-tests/varioqt/VarioQt/UnitTests/UiProfiles/fixtures"
for prof in test.xml testrbw.xml; do
    if [[ -f "$UI_FIXTURES/$prof" ]]; then
        cp -- "$UI_FIXTURES/$prof" "$APPDIR/usr/share/onex-simulator/rescpy/ui/$prof"
    fi
done

desktop-file-validate "$SCRIPT_DIR/OneXSimulator.desktop"

echo "=== 3/4 Bundling Qt and shared libraries via linuxdeploy ==="
export APPIMAGE_EXTRACT_AND_RUN=1
export PATH="$TOOLS_DIR:$PATH"
export QMAKE="$(command -v qmake)"
QT_PLUGINS_SRC="$("$QMAKE" -query QT_INSTALL_PLUGINS)"
if [[ -f "$QT_PLUGINS_SRC/platforms/libqoffscreen.so" ]]; then
    mkdir -p "$APPDIR/usr/plugins/platforms"
    cp -- "$QT_PLUGINS_SRC/platforms/libqoffscreen.so" "$APPDIR/usr/plugins/platforms/"
fi
export EXTRA_QT_PLUGINS="sqldrivers;imageformats;platforms;xcbglintegrations;iconengines"
export VERSION="$APP_VERSION"

"$LINUXDEPLOY" --appdir "$APPDIR" \
    --executable "$APPDIR/usr/bin/VarioQtDesktop" \
    --desktop-file "$SCRIPT_DIR/OneXSimulator.desktop" \
    --icon-file "$SCRIPT_DIR/onex-simulator.png" \
    --plugin qt

# Install custom XDG-aware AppRun after linuxdeploy so it is not overwritten.
rm -f "$APPDIR/AppRun"
cp -- "$SCRIPT_DIR/AppRun" "$APPDIR/AppRun"
chmod 755 "$APPDIR/AppRun"
chmod -R a+rX "$APPDIR"

echo "=== 4/4 Packing AppImage via appimagetool ==="
rm -f "$ARTIFACT"
APPIMAGETOOL_ARGS=()
if [[ -f "$TOOLS_DIR/runtime-${APP_ARCH}" ]]; then
    APPIMAGETOOL_ARGS+=(--runtime-file "$TOOLS_DIR/runtime-${APP_ARCH}")
fi
ARCH="$APP_ARCH" "$APPIMAGETOOL" "${APPIMAGETOOL_ARGS[@]}" "$APPDIR" "$ARTIFACT"
chmod 755 "$ARTIFACT"

echo "Built AppImage: $ARTIFACT"
sha256sum "$ARTIFACT"
ls -lh "$ARTIFACT"
