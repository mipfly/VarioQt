# VarioQt

VarioQt is the flight application of the OneX instrument: a Qt 5 Widgets
program that runs on the device and, with the hardware stubbed out, on an
ordinary Linux desktop. This repository holds the application source
(`VarioQt/`), its device resources and default layouts (`VarioQt/rescpy/`),
the supervisor init script that starts it on the device
(`VarioQt/rescpy/S90varioqt`) and the cross-compilation script.

## Build

See `BUILDING.md` for the details. In short:

```sh
# Desktop
mkdir ../build-desktop && cd ../build-desktop
qmake ../varioqt/VarioQt/VarioQt.pro && make -j"$(nproc)"

# Instrument (armv7 hard-float), with the OneX-SDK toolchain
export ONEX_SDK=~/sdk/arm-buildroot-linux-gnueabihf_sdk-buildroot
./scripts/cross-compile.sh
```

The build needs no other OneX repository.

## Related repositories

| Repository | Role |
| --- | --- |
| OneX-SDK | Instructions, provenance and installer for the ARM SDK |
| OneX-Tools | Layout editor, OneXManager and the browser device client; consumes the widget catalog, fonts and resources of a compatible VarioQt revision |
| OneX-System | USB service and agent, USB packages and bundles, release manifest and bundle builders; consumes the VarioQt executable and resources as hash-pinned inputs |
| OneX-Documentation | User manual, protocol and contract documentation |
| OneX-Tests | Tests, fixtures and the multi-repository staging tool |
| OneX-Development | Architecture and migration records |

## Licensing

Project-owned VarioQt code is licensed under the GNU General Public License,
version 3 or (at your option) any later version (`GPL-3.0-or-later`); the full
text is in `LICENSE`. Third-party code, fonts and data keep their own licences
and notices, listed with their scope and open items in `THIRD_PARTY_NOTICES.md`.
The Arial-derived bitmap fonts are unresolved, so the repository is not yet
cleared for public redistribution.

## Airspace files

This public repository and its history contain no airspace datasets; the
bundled OpenAir files were excluded by the owner because their redistribution
terms were not established. Airspace support is unchanged: VarioQt reads
OpenAir `.txt` files from the `airspace/` folder of its data directory
(`/mnt/mipfly/airspace` on the instrument), lists them under
*Navigation Maps > Airspace*, and accepts `.txt` files received over
Bluetooth into that folder. Obtain airspace files from a source whose terms
allow your use, copy them to that folder (over USB or Bluetooth on the
instrument, into the `airspace/` folder of the desktop runtime directory, or
into `VarioQt/rescpy/airspace/` for the browser simulator in `VarioQt/Sim/`)
and select them in the menu. The OneX pilot manual describes the procedure.
