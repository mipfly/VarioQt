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
Some of them (LK8000 files under GPL-2.0-only, Arial-derived bitmap fonts,
airspace data without redistribution terms) are unresolved, so the repository
is not yet cleared for public redistribution.
