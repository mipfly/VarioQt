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
    qmake ../varioqt/VarioQt/VarioQt.pro
    make -j$(nproc)
    ./VarioQt

Pick the right `.pro` file. `VarioQt.pro` is the development build.
`VarioQt_Release.pro` includes it, then switches on the hardware (`USE_GPS`,
`USE_SERIAL`, `USE_SOUND`), raises optimisation to `-O3` and links `libgpiod`.
The device is built from the release file. It doesn't work on a desktop.

`VarioQt.pro` opens the default ALSA PCM device at start-up and aborts if it
cannot be opened, so run it on a host with working sound output.

Two further host targets build an executable named `VarioQtDesktop` with the
hardware stubbed out:

| Project | Target |
|---|---|
| `VarioQt_Desktop.pro` | Native desktop application with the native IGC workflow (`VARIOQT_DESKTOP_IGC`) |
| `VarioQt_Simulator.pro` | Native desktop application with the simulator input bridge (`VARIOQT_DESKTOP_SIMULATOR`); needs `libX11` |

Build them out of tree the same way, then start them through the private-runtime
helper, which copies the resources and falls back to null sound output:

    VarioQt/Desktop/run.sh /absolute/path/to/VarioQtDesktop

`VarioQt/Desktop/README.md` describes the helper and the keyboard controls.

The OneX ARM target is LIVE-only: DEMO and Replay sources are built only by the
Desktop and Simulator targets (`build/simulation.pri`); the ARM project files reject them.

## Cross-compiling for the instrument

### Getting the SDK

You need the instrument's toolchain and Qt sysroot. They come as one
relocatable Buildroot SDK tarball (about 300 MB):

[arm-buildroot-linux-gnueabihf_sdk-buildroot.tar.gz](https://drive.google.com/file/d/1D0iUqoMJF70BHUJw484B0FNcWbSaDIr8/view?usp=sharing)

Download it in a browser. Google Drive shows a "can't scan for viruses"
page for files this size, so `wget` on the link fetches that page instead of
the tarball. The real file is a gzip-compressed tar of 296,027,145 bytes:

    sha256sum arm-buildroot-linux-gnueabihf_sdk-buildroot.tar.gz
    # 72d5a01ebd72b1ed539aee2ba66225f9940f856314f3124c39862d593c616265

That digest was computed from a download of this link on 2026-11-30 and
cross-checked against the file host's own checksum. The SDK owner hasn't
published one, so it tells you that you got the same file, not who made it.

Then unpack it anywhere and run its relocation script once:

    tar xf arm-buildroot-linux-gnueabihf_sdk-buildroot.tar.gz
    cd arm-buildroot-linux-gnueabihf_sdk-buildroot
    ./relocate-sdk.sh

That directory is your `ONEX_SDK` (`VARIOQT_SDK` is still accepted). It's about 1 GB unpacked and doesn't
need a Buildroot checkout. The SDK's tools are x86_64 Linux programs that need
glibc 2.38 or later on the host; apart from `make`, `file` and the usual shell
tools nothing else is required, and nothing needs root.

The OneX-SDK repository records what is known about this SDK
(`sdk-manifest.json`, `PROVENANCE.md`) and provides `scripts/install-sdk.sh`,
which checks the archive's SHA-256 before unpacking and relocating it, and
`env/onex-sdk-env.sh`, which sets `ONEX_SDK` and `VARIOQT_SDK`. Its `scripts/check-sdk.sh`
checks an installed SDK, including that it was relocated to where it now is.

The SDK has to match the libraries on the device. A binary built against
another ARM Qt sysroot, such as Yocto or a Debian armhf one, may compile but
fail to start on the instrument. Use the SDK that matches the firmware.

### Building

Point `ONEX_SDK` (or the older `VARIOQT_SDK`) at the unpacked SDK and run the script from the repository
root:

    export ONEX_SDK=~/sdk/arm-buildroot-linux-gnueabihf_sdk-buildroot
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

**qmake says `Could not find qmake spec 'devices/linux-buildroot-g++'`.** You
skipped `relocate-sdk.sh`, or ran it before moving the SDK. Run it again from
the SDK's final location. (`qmake -query` still prints the mkspec in that
state, so the check in `cross-compile.sh` doesn't catch it; an SDK whose
`qmake` "reports no mkspec" at all is broken the same way.)

**The binary builds but exits immediately on the device.** This is usually a
library mismatch rather than a bug, meaning the SDK doesn't match the
firmware. The init script logs every run's exit code and the binary's md5 to
`/mnt/mipfly/crashes.log`, so start there.
