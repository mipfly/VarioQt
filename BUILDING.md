# Building VarioQt

VarioQt is a Qt 5 Widgets application. It runs on the instrument and on an
ordinary Linux desktop. Most of the work happens on the desktop: the
hardware-facing code is stubbed out at compile time, so a desktop build gives
you the whole UI, driven from a replayed IGC file.

Start with the desktop build. You only need to cross-compile to put a binary on
a device.

## The target

| | |
|---|---|
| SoC | Allwinner T113-S3, dual Cortex-A7 |
| ABI | armv7 hard-float, NEON (VFPv4) |
| OS | Buildroot rootfs, glibc |
| Qt | 5.15.14, `linuxfb` platform (no X11, no Wayland) |
| Toolchain | gcc 14.3.0, `arm-buildroot-linux-gnueabihf` |

The code tells the device from the desktop by `__ARMEL__`. The cross compiler
defines it and a desktop compiler does not, so there's no flag to set.

## Desktop build

You need Qt 5.15 with Widgets, Bluetooth, Network, SerialPort, Sql and DBus,
plus the ALSA, OpenSSL and Eigen headers. On Debian or Ubuntu:

    sudo apt install build-essential qtbase5-dev qtconnectivity5-dev \
        libqt5serialport5-dev qttools5-dev-tools \
        libasound2-dev libssl-dev libeigen3-dev

Build out of tree, the same way Qt Creator does:

    mkdir ../build-desktop && cd ../build-desktop
    qmake ../varioqtrewrite/VarioQt/VarioQt.pro
    make -j$(nproc)
    ./VarioQt

Pick the right `.pro` file. `VarioQt.pro` is the development build.
`VarioQt_Release.pro` includes it, then switches on the hardware (`USE_GPS`,
`USE_SERIAL`, `USE_SOUND`), raises optimisation to `-O3` and links `libgpiod`.
The device is built from the release file. It doesn't work on a desktop.

## Cross-compiling for the instrument

### Getting the SDK

You need the instrument's toolchain and Qt sysroot. They come as one
relocatable Buildroot SDK tarball (about 300 MB):

[arm-buildroot-linux-gnueabihf_sdk-buildroot.tar.gz](https://drive.google.com/file/d/1D0iUqoMJF70BHUJw484B0FNcWbSaDIr8/view?usp=sharing)

Download it in a browser. Google Drive shows a "can't scan for viruses"
page for files this size, so `wget` on the link fetches that page instead of
the tarball. Then unpack it anywhere and run its relocation script once:

    tar xf arm-buildroot-linux-gnueabihf_sdk-buildroot.tar.gz
    cd arm-buildroot-linux-gnueabihf_sdk-buildroot
    ./relocate-sdk.sh

That directory is your `VARIOQT_SDK`. It's about 1 GB unpacked and doesn't
need a Buildroot checkout.

The OneX-SDK repository records what is known about this SDK
(`sdk-manifest.json`, `PROVENANCE.md`) and provides `scripts/install-sdk.sh`,
which checks the archive's SHA-256 before unpacking and relocating it, and
`env/onex-sdk-env.sh`, which sets `VARIOQT_SDK`. No digest has been published
yet, so a verified install needs the digest from the SDK owner.

The SDK has to match the libraries on the device. A binary built against
another ARM Qt sysroot, such as Yocto or a Debian armhf one, may compile but
fail to start on the instrument. Use the SDK that matches the firmware.

### Building

Point `VARIOQT_SDK` at the unpacked SDK and run the script from the repository
root:

    export VARIOQT_SDK=~/sdk/arm-buildroot-linux-gnueabihf_sdk-buildroot
    ./scripts/cross-compile.sh

The script does a shadow build of `VarioQt_Release.pro` into
`../build-device` and leaves the binary there. It stops if the `qmake` it finds
doesn't target ARM. Without that check, a host `qmake` would quietly produce
an x86 binary that fails only once it's on the device.

    ./scripts/cross-compile.sh --jobs 8 --build-dir /tmp/vq --clean
    ./scripts/cross-compile.sh --deploy root@192.168.1.50

Check what you built:

    file ../build-device/VarioQt
    # ELF 32-bit LSB pie executable, ARM, EABI5 version 1 (GNU/Linux), ...

## Putting a build on a device

The instrument keeps its binaries in `/mnt/mipfly`. Copy a new build there as
`VarioQt.upg` and restart:

    scp ../build-device/VarioQt root@device:/mnt/mipfly/VarioQt.upg
    ssh root@device /etc/init.d/S90varioqt restart

On its next start, `S90varioqt` installs the upgrade:

1. It renames the running binary to the next free `VarioQt.<n>`.
2. It moves `VarioQt.upg` into place.
3. It keeps the five most recent numbered versions.

If the new binary crashes on startup, the script falls back through those
older versions, so a bad build doesn't leave the instrument unusable.
`--deploy` runs the same two commands for you.

## When it goes wrong

**`eigen3/Eigen/...` not found.** The include path is
`$$[QT_SYSROOT]/usr/include/eigen3`. For a cross build that resolves inside the
SDK. On a desktop it resolves to `/usr/include/eigen3`, so install
`libeigen3-dev`.

**`cross-compile.sh` says the qmake "reports no mkspec".** You skipped
`relocate-sdk.sh`, or ran it before moving the SDK. Run it again from the SDK's
final location.

**The binary builds but exits immediately on the device.** This is usually a
library mismatch rather than a bug, meaning the SDK doesn't match the
firmware. The init script logs every run's exit code and the binary's md5 to
`/mnt/mipfly/crashes.log`, so start there.
