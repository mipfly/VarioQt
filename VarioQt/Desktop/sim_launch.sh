#!/bin/bash
# Isolated runtime launcher for the native Qt OneX Desktop Simulator.
set -euo pipefail
umask 077

SCRIPT_DIR=$(CDPATH= cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
VREPO=$(CDPATH= cd -- "$SCRIPT_DIR/.." && pwd)
RESCPY="$VREPO/rescpy"

BIN="$VREPO/../build-desktop/VarioQtDesktop"
RUNTIME_DIR=""
SESSION_FILE=""
RAW_FILE=""
RAW_LINE="0"
IGC_FILE=""
PANEL="rbw"
PROFILE="HDefault.xml"
LANDSCAPE="false"
PREPARE_ONLY=false

while [[ $# -gt 0 ]]; do
    case "$1" in
        --bin) BIN=$(realpath -- "$2"); shift 2 ;;
        --runtime) RUNTIME_DIR="$2"; shift 2 ;;
        --session) SESSION_FILE=$(realpath -- "$2"); shift 2 ;;
        --raw) RAW_FILE=$(realpath -- "$2"); shift 2 ;;
        --raw-line) RAW_LINE="$2"; shift 2 ;;
        --igc) IGC_FILE=$(realpath -- "$2"); shift 2 ;;
        --panel) PANEL="$2"; shift 2 ;;
        --profile) PROFILE="$2"; shift 2 ;;
        --landscape) LANDSCAPE="true"; shift ;;
        --portrait) LANDSCAPE="false"; shift ;;
        --prepare-only) PREPARE_ONLY=true; shift ;;
        *) echo "Unknown option: $1" >&2; exit 2 ;;
    esac
done

if [[ ! -x "$BIN" ]]; then
    echo "VarioQtDesktop binary not found or not executable: $BIN" >&2
    echo "Build first with: $SCRIPT_DIR/sim_build.sh" >&2
    exit 2
fi

if [[ -z "$RUNTIME_DIR" ]]; then
    RUNTIME_DIR=$(mktemp -d /tmp/varioqt-sim-runtime.XXXXXX)
else
    rm -rf "$RUNTIME_DIR"
    mkdir -p "$RUNTIME_DIR"
fi

mkdir -p "$RUNTIME_DIR/config/Techswarm" "$RUNTIME_DIR/home" "$RUNTIME_DIR/cache" \
         "$RUNTIME_DIR/data" "$RUNTIME_DIR/xdg" "$RUNTIME_DIR/flights" \
         "$RUNTIME_DIR/waypointFiles" "$RUNTIME_DIR/taskFiles" "$RUNTIME_DIR/temp/hgt" \
         "$RUNTIME_DIR/crash" "$RUNTIME_DIR/maps"

for asset in ui resources soundm languages airspace; do
    cp -R -- "$RESCPY/$asset" "$RUNTIME_DIR/$asset"
done
cp -- "$RESCPY/changelog.txt" "$RUNTIME_DIR/"

cat > "$RUNTIME_DIR/config/Techswarm/VarioQtDesktop.conf" <<CONFIG
[Ui]
uiFileName=$PROFILE

[ApplicationManager]
landscapeMode=$LANDSCAPE

[Display]
Panel=$PANEL

[WindManager]
NumReadings=40

[navigation]
Airspaces=
MapName=AUTO
HighContrastMap=false
ShowWoods=false
CONFIG

: > "$RUNTIME_DIR/.varioqt-desktop-runtime"

{
    printf '#!/bin/bash\nset -euo pipefail\n'
    printf 'export VARIOQT_DESKTOP_RUNTIME=%q\n' "$RUNTIME_DIR"
    if [[ ${XAUTHORITY+x} ]]; then
        printf 'export XAUTHORITY=%q\n' "$XAUTHORITY"
    else
        printf 'unset XAUTHORITY\n'
    fi
    printf 'export HOME=%q XDG_CONFIG_HOME=%q\n' "$RUNTIME_DIR/home" "$RUNTIME_DIR/config"
    printf 'export XDG_CACHE_HOME=%q XDG_DATA_HOME=%q XDG_RUNTIME_DIR=%q\n' \
           "$RUNTIME_DIR/cache" "$RUNTIME_DIR/data" "$RUNTIME_DIR/xdg"
    printf 'export QT_QPA_PLATFORM="${QT_QPA_PLATFORM:-%s}" QT_QPA_FONTDIR=%q\n' "${QT_QPA_PLATFORM:-xcb}" "$RUNTIME_DIR/resources/fonts"
    printf 'export QT_SCALE_FACTOR=1 QT_SCREEN_SCALE_FACTORS=1 QT_AUTO_SCREEN_SCALE_FACTOR=0 QT_ENABLE_HIGHDPI_SCALING=0 QT_FONT_DPI=96\n'
    printf 'cd -- %q\nexec %q --desktop-sim' "$RUNTIME_DIR" "$BIN"
    if [[ -n "$SESSION_FILE" ]]; then
        printf ' --desktop-session %q' "$SESSION_FILE"
    elif [[ -n "$RAW_FILE" ]]; then
        printf ' --desktop-raw %q --desktop-raw-line %q' "$RAW_FILE" "$RAW_LINE"
    elif [[ -n "$IGC_FILE" ]]; then
        printf ' --desktop-igc %q' "$IGC_FILE"
    fi
    printf '\n'
} > "$RUNTIME_DIR/launch.sh"
chmod 700 "$RUNTIME_DIR/launch.sh"

echo "Prepared isolated simulator runtime: $RUNTIME_DIR"
if $PREPARE_ONLY; then
    echo "Launch with: $RUNTIME_DIR/launch.sh"
else
    exec "$RUNTIME_DIR/launch.sh"
fi
