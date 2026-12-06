# OneX Native Qt Desktop Simulator

The OneX Desktop Simulator (`VarioQtDesktop`) executes the actual production VarioQt UI, navigation, flight-state, and ST7306 display-packing code inside a native Qt desktop shell (`DesktopShellWindow`) without physical OneX hardware, host clock mutation, or production flight recording.

## 1. Prerequisites

- Qt 5 (`Widgets`, `Gui`, `Network`, `Sql`, `SerialPort`, `Bluetooth`, `DBus`, `Test`) and `qmake` (`x86_64`)
- `g++` (C++11), `eigen3`, `libasound`, `libcrypto`, `libgl`
- X11 display (or `QT_QPA_PLATFORM=offscreen` for headless automated tests)

## 2. Source Build, AppImage Build and Launch

```bash
# Out-of-source clean build (defaults to <repo>/../build-desktop):
repositories/varioqt/VarioQt/Desktop/sim_build.sh /path/to/build-desktop

# Build standalone Linux x86_64 AppImage (outputs to builds/sim7/appimage/):
bash repositories/varioqt/VarioQt/packaging/appimage/build-appimage.sh

# Launch empty simulator (source build):
repositories/varioqt/VarioQt/Desktop/sim_launch.sh --bin /path/to/build-desktop/VarioQtDesktop

# Launch standalone AppImage (empty or with a saved JSON session):
./OneXSimulator-1.0.0-x86_64.AppImage
./OneXSimulator-1.0.0-x86_64.AppImage --desktop-session /path/to/session.sim4.json

# Launch directly with a RAW (.log) or IGC (.igc) recording (source build):
repositories/varioqt/VarioQt/Desktop/sim_launch.sh --bin /path/to/build-desktop/VarioQtDesktop --raw /path/to/flight.log
repositories/varioqt/VarioQt/Desktop/sim_launch.sh --bin /path/to/build-desktop/VarioQtDesktop --igc /path/to/flight.igc
```

Local release artifact location: `releases/OneXSimulator/1.0.0/OneXSimulator-1.0.0-x86_64.AppImage`.

## 3. Virtual Hardware Buttons

- **Click** the 4 red enclosure buttons or use keyboard shortcuts:
  - Short press: `Q` (Btn 1 / Back), `W` (Btn 2 / Prev), `E` (Btn 3 / Next), `R` (Btn 4 / Enter)
  - Long press: `A` (Btn 1 / Menu), `S` (Btn 2), `D` (Btn 3), `F` (Btn 4 / Power)

## 4. RAW and IGC Playback, Timeline & Speed Controls

- **RAW (`.log`):** Primary simulation source via private `sim-sock/flight.sock`. Supports `Play`/`Pause`/`Resume`, `Stop`, `Restart (|<)`, timeline slider seeking (with deterministic up-to-30 s pre-roll), and `0.5x`, `1x`, `2x`, `5x`, `10x` playback speeds.
- **IGC (`.igc`):** Replay via `ReplayService`. Supports `Play`/`Pause`/`Resume`, `Stop`, and integer rates (`1x`, `5x`, `10x`).
- **Simulation Clock (`DesktopSimClock`):** Drives `CurrentTimeBox`, `ElapsedTimeBox`, `TakeoffDetect`, `FlightDataRouter`, and `Task` timers using recorded UTC timestamps without altering the host OS clock.

## 5. Resources & Session Management

Click **`Resources...`** in the toolbar to configure and validate:
- Flight source (`RAW` / `IGC` / `None`)
- UI profile (`.xml`)
- Map & Terrain-RGB DEM (`.mbtiles` — read-only symlink)
- Legacy HGT directory (`.hgt` — read-only symlinks)
- OpenAir airspace (`.txt` — isolated copy)
- Waypoints (`.wpt`/`.cup`/`.gpx` — isolated writable copy)
- Task (`.mtk` — isolated writable copy, or cleared for no-task state)

Sessions are saved as versioned JSON (`"version": 1`) referencing external files without copying large binaries into Git.

## 6. Display Panels & Rendering Modes

- **Panels:** `RBW` (4-level Red/Black/CoolWhite/WarmWhite) and `Mono` (1-bpp Black/White).
- **Render Modes:** `ST7306 Native` (default; passes the `300×400`/`400×300` framebuffer through production `St7306::packMonoFrame` / `St7306::packRbwFrame`, decodes exact packed pixels, and scales with nearest-neighbor) and `Logical RGB` (direct unquantized Qt rendering). Switching modes is instantaneous without restarting playback.

## 7. Automated Regression Tests (6 Suites)

```bash
VARIOQT_DESKTOP_BUILD_DIR=/path/to/build-desktop \
  sh repositories/onex-tests/varioqt/VarioQt/UnitTests/run_sim_tests.sh
```

## 8. AppImage XDG Storage & Linux Compatibility

- **XDG Storage Layout (AppImage):**
  - Settings: `$XDG_CONFIG_HOME/OneXSimulator/Techswarm/VarioQtDesktop.conf`
  - Sessions: `$XDG_DATA_HOME/OneXSimulator/sessions/`
  - Writable runtime: `$XDG_DATA_HOME/OneXSimulator/runtime/`
  - Cache: `$XDG_CACHE_HOME/OneXSimulator/`
  - Per-instance sockets: `$XDG_RUNTIME_DIR/OneXSimulator/sock.XXXXXX/flight.sock`
- **Linux Compatibility Requirements:** Linux `x86_64`, `GLIBC >= 2.39`, `GLIBCXX >= 3.4.32`, X11/XCB + OpenGL (`libGL.so.1`), ALSA (`libasound.so.2`), and FUSE (`fusermount`/`libfuse2`, or use `--appimage-extract` / `APPIMAGE_EXTRACT_AND_RUN=1` without FUSE).
- **X11 Authorization (`sim_launch.sh`):** `sim_launch.sh` isolates `HOME` inside the temporary runtime and forwards `XAUTHORITY` if set. If X11 refuses connections, run `export XAUTHORITY="${XAUTHORITY:-$HOME/.Xauthority}"` before launching, or use `QT_QPA_PLATFORM=offscreen` for headless runs.
- **Original Resource Protection:** External RAW, IGC, MBTiles, and HGT files are never modified by the simulator; UI, airspace, waypoint, and task files are staged as isolated copies.

## 9. Accepted Limitations

1. RAW timeline seeking reconstructs flight state using up to 30 seconds of pre-roll before the target timestamp.
2. Historical takeoff time and takeoff altitude cannot be recovered when the recording starts already airborne.
3. RAW and IGC playback expose different capabilities (RAW supports `0.5x..10x` and timeline seek; IGC uses `ReplayService` integer rates without seek).
4. `ST7306 Native` reproduces exact digital ST7306 packed pixel codes, not calibrated optical reflectance or viewing-angle appearance of the physical transflective LCD.
5. Concurrent AppImage instances sharing the same `XDG_DATA_HOME`/`XDG_CONFIG_HOME` are unsupported; use separate XDG directories if running multiple simultaneous instances.
