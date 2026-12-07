#!/bin/bash
# Reproducible cross-platform ZIP distribution assembly for OneX Simulator 1.1.0.
set -euo pipefail

SCRIPT_DIR=$(CDPATH= cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
VQT_DIR=$(CDPATH= cd -- "$SCRIPT_DIR/.." && pwd)
ONEX_ROOT=$(CDPATH= cd -- "$VQT_DIR/../../.." && pwd)

APP_VERSION="${APP_VERSION:-1.1.0}"
LINUX_APPIMAGE="${LINUX_APPIMAGE:-$ONEX_ROOT/releases/OneXSimulator/$APP_VERSION/OneXSimulator-${APP_VERSION}-x86_64.AppImage}"
WIN_EXE="${WIN_EXE:-$ONEX_ROOT/builds/sim-w3w4/windows-pkg/OneXSimulator-${APP_VERSION}-x64.exe}"
STAGE_ROOT="${STAGE_ROOT:-$ONEX_ROOT/builds/sim-w5/stage}"
OUT_ZIP="${OUT_ZIP:-$ONEX_ROOT/releases/OneXSimulator/$APP_VERSION/OneXSimulator-${APP_VERSION}.zip}"

EXPECTED_APPIMAGE_SHA="25b4ae62a5e0eb907d881c3ff038a27f53867f1e03e28ccfe83d319a78aba01c"
EXPECTED_WIN_SHA="e86c50e710c3f34f759925e78b679cfa92b352fbdaaa71023dcd3e26055f111b"
EXPECTED_RAW_SHA="d8586e23b6d2511b1ae26fcf74889b1fe56e420062bdbd0f288a7be816fa9ebb"

ACTUAL_APPIMAGE_SHA=$(sha256sum "$LINUX_APPIMAGE" | awk '{print $1}')
if [[ "$ACTUAL_APPIMAGE_SHA" != "$EXPECTED_APPIMAGE_SHA" ]]; then
    echo "AppImage SHA-256 mismatch: $ACTUAL_APPIMAGE_SHA != $EXPECTED_APPIMAGE_SHA" >&2
    exit 2
fi

ACTUAL_WIN_SHA=$(sha256sum "$WIN_EXE" | awk '{print $1}')
if [[ "$ACTUAL_WIN_SHA" != "$EXPECTED_WIN_SHA" ]]; then
    echo "Windows EXE SHA-256 mismatch: $ACTUAL_WIN_SHA != $EXPECTED_WIN_SHA" >&2
    exit 2
fi

DIST="$STAGE_ROOT/OneXSimulator-${APP_VERSION}"
rm -rf "$DIST"
mkdir -p "$DIST/resources/ui" "$DIST/resources/raw" "$DIST/resources/igc" \
         "$DIST/resources/maps" "$DIST/resources/airspace" \
         "$DIST/sessions" "$DIST/licenses"

cp -p -- "$LINUX_APPIMAGE" "$DIST/OneXSimulator-${APP_VERSION}-x86_64.AppImage"
cp -p -- "$WIN_EXE" "$DIST/OneXSimulator-${APP_VERSION}-x64.exe"

# Shared offline resources
cp -- "$VQT_DIR/rescpy/ui/default.xml" "$VQT_DIR/rescpy/ui/HDefault.xml" "$DIST/resources/ui/"
cp -- "$ONEX_ROOT/repositories/onex-tests/varioqt/VarioQt/UnitTests/UiProfiles/fixtures/test.xml" \
      "$ONEX_ROOT/repositories/onex-tests/varioqt/VarioQt/UnitTests/UiProfiles/fixtures/testrbw.xml" \
      "$DIST/resources/ui/"
cp -- "$ONEX_ROOT/builds/col9a/xml/col9a-portrait-rbw-explicit.xml" \
      "$ONEX_ROOT/builds/col9a/xml/col9a-portrait-mono.xml" \
      "$ONEX_ROOT/builds/col9a/xml/col9a-landscape-rbw-explicit.xml" \
      "$DIST/resources/ui/"

cp -- "$ONEX_ROOT/builds/sim3a/fixtures/raw.log" "$DIST/resources/raw/raw.log"
ACTUAL_RAW_SHA=$(sha256sum "$DIST/resources/raw/raw.log" | awk '{print $1}')
if [[ "$ACTUAL_RAW_SHA" != "$EXPECTED_RAW_SHA" ]]; then
    echo "raw.log SHA-256 mismatch: $ACTUAL_RAW_SHA != $EXPECTED_RAW_SHA" >&2
    exit 2
fi

cp -- "$ONEX_ROOT/repositories/onex-tests/varioqt/VarioQt/UnitTests/Replay/fixtures/2026-09-26-NO-LOCATION-1.IGC" \
      "$DIST/resources/igc/2026-09-26-NO-LOCATION-1.IGC"
cp -- "$ONEX_ROOT/builds/sim3a/fixtures/maps/portugal_serra_estrela.mbtiles" \
      "$DIST/resources/maps/portugal_serra_estrela.mbtiles"
cp -- "$VQT_DIR/rescpy/airspace/pt_asp_v1.txt" "$DIST/resources/airspace/pt_asp_v1.txt"

# Portable relative-path sessions (no absolute workspace paths)
write_raw_session() {
    local out="$1" ui="$2" panel="$3" landscape="$4"
    cat > "$out" <<JSON
{
  "version": 1,
  "flightSource": "../resources/raw/raw.log",
  "uiProfile": "../resources/ui/${ui}",
  "panel": "${panel}",
  "landscape": ${landscape},
  "darkTheme": false,
  "resources": {
    "mbtiles": "../resources/maps/portugal_serra_estrela.mbtiles",
    "airspace": "../resources/airspace/pt_asp_v1.txt",
    "hgtDir": "",
    "waypoints": "",
    "task": ""
  }
}
JSON
}

write_raw_session "$DIST/sessions/portugal-reference.sim4.json"     "test.xml"                       "rbw"  "false"
write_raw_session "$DIST/sessions/portugal-rbw-explicit.sim4.json"  "testrbw.xml"                    "rbw"  "false"
write_raw_session "$DIST/sessions/portugal-rbw-mono.sim4.json"      "col9a-portrait-mono.xml"        "rbw"  "false"
write_raw_session "$DIST/sessions/portugal-physical-mono.sim4.json" "col9a-portrait-mono.xml"        "mono" "false"
write_raw_session "$DIST/sessions/portugal-rbw-landscape.sim4.json" "col9a-landscape-rbw-explicit.xml" "rbw" "true"

cat > "$DIST/sessions/igc-replay.sim4.json" <<JSON
{
  "version": 1,
  "flightSource": "../resources/igc/2026-09-26-NO-LOCATION-1.IGC",
  "uiProfile": "../resources/ui/testrbw.xml",
  "panel": "rbw",
  "landscape": false,
  "darkTheme": false,
  "resources": {
    "mbtiles": "",
    "airspace": "",
    "hgtDir": "",
    "waypoints": "",
    "task": ""
  }
}
JSON

# Documentation and licenses
for doc in README.md RELEASE_NOTES.md PROVENANCE.txt THIRD_PARTY_NOTICES.txt; do
    cp -- "$SCRIPT_DIR/cross-platform/$doc" "$DIST/$doc"
done
cp -- "$ONEX_ROOT/repositories/varioqt/LICENSE" "$DIST/licenses/GPL-3.0-VarioQt.txt"
cp -- "$ONEX_ROOT/repositories/varioqt/THIRD_PARTY_NOTICES.md" "$DIST/licenses/THIRD_PARTY_NOTICES.md"

chmod -R u+rwX,go+rX,go-w "$DIST"
chmod 0755 "$DIST/OneXSimulator-${APP_VERSION}-x86_64.AppImage" "$DIST/OneXSimulator-${APP_VERSION}-x64.exe"

(cd "$DIST" && find . -type f ! -name SHA256SUMS -printf '%P\n' | sort | xargs sha256sum > SHA256SUMS)
(cd "$DIST" && sha256sum -c SHA256SUMS >/dev/null)

# Create final ZIP preserving POSIX executable permissions
mkdir -p "$(dirname -- "$OUT_ZIP")"
rm -f "$OUT_ZIP" "${OUT_ZIP}.sha256"
(cd "$STAGE_ROOT" && zip -9 -q -r "$OUT_ZIP" "OneXSimulator-${APP_VERSION}")
zip -T "$OUT_ZIP" >/dev/null
(cd "$(dirname -- "$OUT_ZIP")" && sha256sum "$(basename -- "$OUT_ZIP")" > "$(basename -- "$OUT_ZIP").sha256")
(cd "$(dirname -- "$OUT_ZIP")" && sha256sum -c "$(basename -- "$OUT_ZIP").sha256")

echo "Created archive: $OUT_ZIP"
ls -lh "$OUT_ZIP" "${OUT_ZIP}.sha256"
cat "${OUT_ZIP}.sha256"
