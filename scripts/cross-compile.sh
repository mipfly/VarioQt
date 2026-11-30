#!/bin/sh
#
# Cross-compile VarioQt for the instrument.
#
# Needs a Qt SDK for the target: either a Buildroot output/host directory or an
# unpacked relocatable SDK tarball. Point ONEX_SDK (or the older VARIOQT_SDK)
# at it, or pass --sdk.
#
#     ONEX_SDK=~/sdk/arm-buildroot-linux-gnueabihf_sdk-buildroot ./scripts/cross-compile.sh
#
# The build is a shadow build: nothing is written inside the source tree. See
# BUILDING.md for how to get an SDK and how to put the result on a device.

set -e

usage() {
    cat <<USAGE
usage: cross-compile.sh [--sdk DIR] [--build-dir DIR] [--jobs N]
                       [--deploy [USER@]HOST] [--clean]

  --sdk DIR        Buildroot output/host, or an unpacked SDK (\$ONEX_SDK, then \$VARIOQT_SDK)
  --build-dir DIR  where to build (\$BUILD_DIR, default ../build-device)
  --jobs N         parallel compile jobs (\$JOBS, default: all cores)
  --deploy HOST    scp the binary to HOST as an upgrade and restart VarioQt
  --clean          re-run qmake from scratch
USAGE
}

SRC_DIR=$(cd "$(dirname "$0")/.." && pwd)
SDK=${ONEX_SDK:-${VARIOQT_SDK:-}}
BUILD_DIR=${BUILD_DIR:-$SRC_DIR/../build-device}
JOBS=${JOBS:-$(nproc 2>/dev/null || echo 4)}
DEPLOY=
CLEAN=

while [ $# -gt 0 ]; do
    case $1 in
        --sdk)       SDK=$2;       shift 2 ;;
        --build-dir) BUILD_DIR=$2; shift 2 ;;
        --jobs|-j)   JOBS=$2;      shift 2 ;;
        --deploy)    DEPLOY=$2;    shift 2 ;;
        --clean)     CLEAN=1;      shift ;;
        -h|--help)   usage; exit 0 ;;
        *)           echo "cross-compile.sh: unknown argument '$1'" >&2
                     usage >&2; exit 2 ;;
    esac
done

if [ -z "$SDK" ]; then
    echo "cross-compile.sh: set ONEX_SDK or VARIOQT_SDK (or pass --sdk) to a target Qt SDK." >&2
    echo "See BUILDING.md." >&2
    exit 2
fi

QMAKE=$SDK/bin/qmake
if [ ! -x "$QMAKE" ]; then
    echo "cross-compile.sh: no qmake at $QMAKE" >&2
    exit 2
fi

# A host qmake here would silently produce an x86 binary that fails to start on
# the instrument, so check the SDK really is a cross one before spending the
# compile on it.
if ! "$QMAKE" -query QMAKE_XSPEC | grep -q .; then
    echo "cross-compile.sh: $QMAKE reports no mkspec; is the SDK relocated?" >&2
    exit 2
fi
case $("$QMAKE" -query QMAKE_XSPEC) in
    *buildroot*|*arm*) ;;
    *) echo "cross-compile.sh: $QMAKE targets $("$QMAKE" -query QMAKE_XSPEC)," >&2
       echo "  which is not the instrument. Wrong SDK?" >&2
       exit 2 ;;
esac

mkdir -p "$BUILD_DIR"
BUILD_DIR=$(cd "$BUILD_DIR" && pwd)
[ -n "$CLEAN" ] && rm -f "$BUILD_DIR/Makefile"

if [ ! -f "$BUILD_DIR/Makefile" ]; then
    echo "==> qmake in $BUILD_DIR"
    (cd "$BUILD_DIR" && "$QMAKE" "$SRC_DIR/VarioQt/VarioQt_Release.pro")
fi

echo "==> make -j$JOBS"
make -C "$BUILD_DIR" -j"$JOBS"

BIN=$BUILD_DIR/VarioQt
echo
echo "built $BIN"
file "$BIN" 2>/dev/null || true

if [ -n "$DEPLOY" ]; then
    # S90varioqt picks up VarioQt.upg on its next start: it keeps the running
    # binary numbered as a fallback and only then swaps the new one in, so the
    # instrument can roll back a bad build by itself.
    echo "==> deploying to $DEPLOY"
    scp "$BIN" "$DEPLOY:/mnt/mipfly/VarioQt.upg"
    ssh "$DEPLOY" '/etc/init.d/S90varioqt restart'
fi
