# OneX Simulator — Linux x86_64 AppImage Packaging

## Overview

Packages the native Qt OneX Desktop Simulator (`VarioQtDesktop`) as a standalone `x86_64` AppImage (`OneXSimulator-<version>-x86_64.AppImage`) using:

- `VarioQt/Desktop/sim_build.sh`
- `linuxdeploy-x86_64.AppImage`
- `linuxdeploy-plugin-qt-x86_64.AppImage`
- `appimagetool-x86_64.AppImage`

## Files

- `version.env` — Application name, ID, version, and target architecture.
- `OneXSimulator.desktop` — Desktop entry metadata.
- `onex-simulator.png` — 256×256 application icon derived from `VarioQt/Desktop/device.png`.
- `AppRun` — XDG-isolated runtime bootstrapper (never writes inside `AppDir`).
- `build-appimage.sh` — Out-of-source AppDir assembly and AppImage creation script.

## Build

```bash
bash repositories/varioqt/VarioQt/packaging/appimage/build-appimage.sh
```

Output artifact: `builds/sim7/appimage/OneXSimulator-1.0.0-x86_64.AppImage`.

## XDG Directory Layout

- `$XDG_CONFIG_HOME/OneXSimulator/Techswarm/VarioQtDesktop.conf` — Persistent settings.
- `$XDG_DATA_HOME/OneXSimulator/sessions/` — User session files.
- `$XDG_DATA_HOME/OneXSimulator/runtime/` — Writable runtime (`ui/`, `waypointFiles/`, `taskFiles/`, `airspace/`, `flights/`, `maps/`, `temp/hgt/`, `defaultTask.mtk`).
- `$XDG_CACHE_HOME/OneXSimulator/` — Qt/application cache.
- `$XDG_RUNTIME_DIR/OneXSimulator/sock.XXXXXX/` — Per-instance private flight input socket (`flight.sock`).

## Linux Compatibility Baseline

- Linux `x86_64`, `GLIBC >= 2.39`, `GLIBCXX >= 3.4.32`, X11/XCB + OpenGL (`libGL.so.1`), ALSA (`libasound.so.2`), FUSE (`fusermount` or `--appimage-extract`).
