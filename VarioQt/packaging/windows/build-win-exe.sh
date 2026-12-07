#!/bin/bash
# Reproducible packaging script for standalone Windows x64 OneXSimulator-1.1.0-x64.exe.
set -euo pipefail

SCRIPT_DIR=$(CDPATH= cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
VQT_DIR=$(CDPATH= cd -- "$SCRIPT_DIR/../.." && pwd)
ONEX_ROOT=$(CDPATH= cd -- "$VQT_DIR/../../.." && pwd)

APP_VERSION="${APP_VERSION:-1.1.0}"
MXE_ROOT="${MXE_ROOT:-$ONEX_ROOT/builds/win-toolchain/mxe}"
MXE_PREFIX="$MXE_ROOT/usr/x86_64-w64-mingw32.shared"
WIN_BIN="${1:-$ONEX_ROOT/builds/sim-w2/windows-build/VarioQtDesktop.exe}"
OUT_DIR="${2:-$ONEX_ROOT/builds/sim-w3w4/windows-pkg}"
OUT_EXE="$OUT_DIR/OneXSimulator-${APP_VERSION}-x64.exe"

if [[ ! -x "$WIN_BIN" && ! -f "$WIN_BIN" ]]; then
    echo "Missing Windows VarioQtDesktop.exe: $WIN_BIN" >&2
    exit 2
fi

CXX="$MXE_ROOT/usr/bin/x86_64-w64-mingw32.shared-g++"
CC="$MXE_ROOT/usr/bin/x86_64-w64-mingw32.shared-gcc"
OBJDUMP="$MXE_ROOT/usr/bin/x86_64-w64-mingw32.shared-objdump"

mkdir -p "$OUT_DIR"
OUT_DIR=$(CDPATH= cd -- "$OUT_DIR" && pwd)
STAGE="$OUT_DIR/payload-stage"
rm -rf "$STAGE"
mkdir -p "$STAGE/plugins/platforms" "$STAGE/plugins/sqldrivers" "$STAGE/plugins/imageformats" \
         "$STAGE/rescpy" "$STAGE/licenses"

cp -- "$WIN_BIN" "$STAGE/VarioQtDesktop.exe"
cp -- "$SCRIPT_DIR/qt.conf" "$STAGE/qt.conf"

# Qt5 plugins required for GUI, offscreen testing, SQLite MBTiles, and image formats
cp -- "$MXE_PREFIX/qt5/plugins/platforms/qwindows.dll" "$STAGE/plugins/platforms/"
cp -- "$MXE_PREFIX/qt5/plugins/platforms/qoffscreen.dll" "$STAGE/plugins/platforms/"
cp -- "$MXE_PREFIX/qt5/plugins/sqldrivers/qsqlite.dll" "$STAGE/plugins/sqldrivers/"
for plug in qgif.dll qico.dll qjpeg.dll qsvg.dll; do
    cp -- "$MXE_PREFIX/qt5/plugins/imageformats/$plug" "$STAGE/plugins/imageformats/"
done

# Copy complete recursive PE DLL dependency closure
python3 "$ONEX_ROOT/builds/sim-w3w4/resolve_pe_deps.py" >/dev/null
DLLS=(
    icudt78.dll icuin78.dll icuuc78.dll
    libbrotlicommon.dll libbrotlidec.dll libbz2.dll
    libcrypto-4-x64.dll libfreetype-6.dll libgcc_s_seh-1.dll
    libglib-2.0-0.dll libharfbuzz-0.dll libiconv-2.dll libintl-8.dll
    libjpeg-10.dll libpcre2-16-0.dll libpcre2-8-0.dll libpng16-16.dll
    libsqlite3-0.dll libssl-4-x64.dll libstdc++-6.dll libwinpthread-1.dll
    libzstd.dll zlib1.dll
)
QT_DLLS=(
    Qt5Bluetooth.dll Qt5Core.dll Qt5Gui.dll Qt5Network.dll
    Qt5SerialPort.dll Qt5Sql.dll Qt5Svg.dll Qt5Widgets.dll
)
for d in "${DLLS[@]}"; do
    cp -- "$MXE_PREFIX/bin/$d" "$STAGE/$d"
done
for d in "${QT_DLLS[@]}"; do
    cp -- "$MXE_PREFIX/qt5/bin/$d" "$STAGE/$d"
done

# Runtime resources (excluding historical airspace/logs/maps)
for asset in resources soundm languages ui; do
    cp -R -- "$VQT_DIR/rescpy/$asset" "$STAGE/rescpy/$asset"
done
cp -- "$VQT_DIR/rescpy/changelog.txt" "$VQT_DIR/rescpy/defaultTask.mtk" "$STAGE/rescpy/"

UI_FIXTURES="$ONEX_ROOT/repositories/onex-tests/varioqt/VarioQt/UnitTests/UiProfiles/fixtures"
for prof in test.xml testrbw.xml; do
    cp -- "$UI_FIXTURES/$prof" "$STAGE/rescpy/ui/$prof"
done

# License texts and third-party notices
cp -- "$ONEX_ROOT/repositories/varioqt/LICENSE" "$STAGE/licenses/GPL-3.0-VarioQt.txt"
cp -- "$ONEX_ROOT/repositories/varioqt/THIRD_PARTY_NOTICES.md" "$STAGE/licenses/THIRD_PARTY_NOTICES.md"
if [[ -f "$ONEX_ROOT/releases/OneXSimulator/1.1.0/THIRD_PARTY_NOTICES.txt" ]]; then
    cp -- "$ONEX_ROOT/releases/OneXSimulator/1.1.0/THIRD_PARTY_NOTICES.txt" "$STAGE/THIRD_PARTY_NOTICES.txt"
fi

# Build payload.zip
PAYLOAD_ZIP="$OUT_DIR/payload.zip"
rm -f "$PAYLOAD_ZIP"
(cd "$STAGE" && zip -9 -q -r "$PAYLOAD_ZIP" .)

# Build static Win32 GUI launcher with embedded zlib inflate
ZLIB_SRC_TAR=$(ls "$MXE_ROOT/pkg"/zlib-*.tar.* | head -n 1)
ZLIB_WORK="$OUT_DIR/zlib-src"
rm -rf "$ZLIB_WORK"
mkdir -p "$ZLIB_WORK"
tar -xf "$ZLIB_SRC_TAR" -C "$ZLIB_WORK" --strip-components=1

ZLIB_OBJS=()
for cfile in adler32.c crc32.c inffast.c inflate.c inftrees.c zutil.c; do
    "$CC" -Os -I"$ZLIB_WORK" -c "$ZLIB_WORK/$cfile" -o "$ZLIB_WORK/${cfile%.c}.o"
    ZLIB_OBJS+=("$ZLIB_WORK/${cfile%.c}.o")
done

LAUNCHER_EXE="$OUT_DIR/launcher-stub.exe"
"$CC" -std=c11 -Os -Wall -Wextra -mwindows -municode \
    -I"$ZLIB_WORK" "$SCRIPT_DIR/win_launcher.c" "${ZLIB_OBJS[@]}" -lshell32 -lole32 -o "$LAUNCHER_EXE"

cat "$LAUNCHER_EXE" "$PAYLOAD_ZIP" > "$OUT_EXE"
zip -A "$OUT_EXE" >/dev/null
chmod 755 "$OUT_EXE"

echo "Built standalone Windows EXE: $OUT_EXE"
sha256sum "$OUT_EXE"
ls -lh "$OUT_EXE"
