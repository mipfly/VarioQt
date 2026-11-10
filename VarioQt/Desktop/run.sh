#!/bin/bash
# Stage real application assets privately; never use the OneX init script.
set -euo pipefail
umask 077
prepare_only=false
layout_source=''
while [[ $# -gt 0 ]]; do
    case "$1" in
        --prepare-only) prepare_only=true; shift ;;
        --layout)
            [[ $# -ge 2 && -f "$2" ]] || { echo 'Missing local XML layout' >&2; exit 2; }
            layout_source=$(realpath -- "$2"); shift 2 ;;
        *) break ;;
    esac
done
if [[ $# -lt 1 ]]; then
    echo "Usage: $0 [--prepare-only] [--layout local.xml] /absolute/path/to/VarioQtDesktop [application arguments]" >&2
    exit 2
fi
binary=$(realpath -- "$1")
shift
if [[ ! -x "$binary" || $(basename -- "$binary") != VarioQtDesktop ]]; then
    echo "Expected the executable built by VarioQt_Desktop.pro: VarioQtDesktop" >&2
    exit 2
fi
repo=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
runtime=$(mktemp -d /tmp/varioqt-desktop-runtime.XXXXXX)
mkdir -p "$runtime/config/Techswarm" "$runtime/home" "$runtime/cache" \
         "$runtime/data" "$runtime/xdg" "$runtime/flights" "$runtime/waypointFiles" \
         "$runtime/taskFiles" "$runtime/temp" "$runtime/crash"
for asset in ui resources soundm languages; do
    cp -R -- "$repo/rescpy/$asset" "$runtime/$asset"
done
cp -- "$repo/rescpy/defaultTask.mtk" "$repo/rescpy/changelog.txt" "$runtime/"
cat > "$runtime/config/Techswarm/VarioQtDesktop.conf" <<'CONFIG'
[Ui]
uiFileName=HDefault.xml
[ApplicationManager]
landscapeMode=true
CONFIG
if [[ -n "$layout_source" ]]; then
    # Copy bytes unchanged; the existing Qt XML loader remains authoritative.
    cp -- "$layout_source" "$runtime/ui/desktop-selected.xml"
    sed -i 's/^uiFileName=.*/uiFileName=desktop-selected.xml/' "$runtime/config/Techswarm/VarioQtDesktop.conf"
fi
: > "$runtime/.varioqt-desktop-runtime"
# printf %q keeps paths literal even if the workspace/binary path contains spaces.
{
    printf '#!/bin/bash\nset -euo pipefail\n'
    printf 'export VARIOQT_DESKTOP_RUNTIME=%q\n' "$runtime"
    # Preserve a supplied cookie; otherwise rely on local-user X11 authorization.
    # Never infer a cookie from another user's home after isolating HOME.
    if [[ ${XAUTHORITY+x} ]]; then
        printf 'export XAUTHORITY=%q\n' "$XAUTHORITY"
    else
        printf 'unset XAUTHORITY\n'
    fi
    printf 'export HOME=%q XDG_CONFIG_HOME=%q\n' "$runtime/home" "$runtime/config"
    printf 'export XDG_CACHE_HOME=%q XDG_DATA_HOME=%q XDG_RUNTIME_DIR=%q\n' \
           "$runtime/cache" "$runtime/data" "$runtime/xdg"
    printf 'export QT_QPA_PLATFORM=%q QT_QPA_FONTDIR=%q\n' "${QT_QPA_PLATFORM:-xcb}" "$runtime/resources/fonts"
    printf 'export QT_SCALE_FACTOR=1 QT_SCREEN_SCALE_FACTORS=1 QT_AUTO_SCREEN_SCALE_FACTOR=0 QT_ENABLE_HIGHDPI_SCALING=0 QT_FONT_DPI=96\n'
    printf 'cd -- %q\nexec %q' "$runtime" "$binary"
    if [[ $# -gt 0 ]]; then printf ' %q' "$@"; fi
    printf '\n'
} > "$runtime/launch.sh"
chmod 700 "$runtime/launch.sh"
echo "Private desktop runtime: $runtime"
if $prepare_only; then
    echo "Prepared only; application not launched. Later run: $runtime/launch.sh"
else
    exec "$runtime/launch.sh"
fi
