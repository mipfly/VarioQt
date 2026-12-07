# OneX Simulator 1.1.0 — Cross-Platform Portable Distribution

This archive contains the self-contained Linux `x86_64` and Windows `x64` executables of **OneX Simulator 1.1.0**, shared offline demonstration resources, and portable `.sim4.json` session files.

## Release Status

- **Linux (`OneXSimulator-1.1.0-x86_64.AppImage`):** Accepted release.
- **Windows (`OneXSimulator-1.1.0-x64.exe`):** Release candidate; **native Windows x64 runtime validation is pending** owner execution on a Windows host.
- **Windows Audio:** Currently unavailable on Desktop Windows builds.
- **Linux ABI Baseline:** Requires `x86_64` Linux with `GLIBC >= 2.38` and `GLIBCXX >= 3.4.32` (and FUSE2/libfuse2 for direct AppImage mounting, or `APPIMAGE_EXTRACT_AND_RUN=1` in container/sandbox environments).
- **Offline Operation:** All demonstration sessions run completely offline using the bundled `resources/` directory; no internet access or physical OneX hardware is required.
- **Historical Airspace Notice:** The bundled `resources/airspace/pt_asp_v1.txt` dataset is historical airspace data provided **for simulation only** and must not be used for real flight navigation.

## Contents (`OneXSimulator-1.1.0/`)

- `OneXSimulator-1.1.0-x86_64.AppImage` — Linux `x86_64` AppImage (Qt 5.15.15).
- `OneXSimulator-1.1.0-x64.exe` — Windows `x64` standalone self-extracting portable EXE (Qt 5.15.19, no installer or administrator rights required).
- `resources/` — Shared offline demonstration assets (`ui/`, `raw/`, `igc/`, `maps/`, `airspace/`).
- `sessions/` — Portable `.sim4.json` session files using relative paths (`../resources/...`):
  - `portugal-reference.sim4.json` — Portugal RAW flight replay (`test.xml`, RBW portrait).
  - `portugal-rbw-explicit.sim4.json` — Portugal RAW flight replay (`testrbw.xml`, RBW explicit portrait).
  - `portugal-rbw-mono.sim4.json` — Portugal RAW flight replay (`col9a-portrait-mono.xml`, RBW panel in `mono` color mode).
  - `portugal-physical-mono.sim4.json` — Portugal RAW flight replay (`col9a-portrait-mono.xml`, Physical Mono panel).
  - `portugal-rbw-landscape.sim4.json` — Portugal RAW flight replay (`col9a-landscape-rbw-explicit.xml`, RBW landscape).
  - `igc-replay.sim4.json` — IGC flight replay (`2026-09-26-NO-LOCATION-1.IGC`, `testrbw.xml`, no map/airspace).
- `licenses/` — Repository license and third-party notices (`GPL-3.0-VarioQt.txt`, `THIRD_PARTY_NOTICES.md`).
- `PROVENANCE.txt`, `RELEASE_NOTES.md`, `THIRD_PARTY_NOTICES.txt`, `SHA256SUMS`.

## Usage

### Linux (`x86_64`)

If your ZIP extraction tool does not preserve POSIX executable permissions, restore them first:

```bash
chmod +x OneXSimulator-1.1.0-x86_64.AppImage
./OneXSimulator-1.1.0-x86_64.AppImage --desktop-session sessions/portugal-rbw-explicit.sim4.json
```

If FUSE is unavailable in your environment, run with:

```bash
APPIMAGE_EXTRACT_AND_RUN=1 ./OneXSimulator-1.1.0-x86_64.AppImage --desktop-session sessions/portugal-rbw-explicit.sim4.json
```

### Windows (`x64`)

Double-click `OneXSimulator-1.1.0-x64.exe`, or run from PowerShell / Command Prompt with a portable session:

```powershell
.\OneXSimulator-1.1.0-x64.exe --desktop-session sessions\portugal-rbw-explicit.sim4.json
```

## Platform Settings, Cache, and Repair

Shared `resources/` are read-only inputs; writable simulator state is isolated per platform:

- **Linux (`x86_64` AppImage):**
  - Settings: `${XDG_CONFIG_HOME:-~/.config}/OneXSimulator/`
  - Runtime & sessions: `${XDG_DATA_HOME:-~/.local/share}/OneXSimulator/`
  - Cache: `${XDG_CACHE_HOME:-~/.cache}/OneXSimulator/`
  - Ephemeral sockets: `${XDG_RUNTIME_DIR:-/tmp}/OneXSimulator/`
- **Windows (`x64` Standalone EXE):**
  - Extracted binary/DLL payload cache: `%LOCALAPPDATA%\OneXSimulator\bin\1.1.0\`
  - Writable runtime & user settings: `%LOCALAPPDATA%\OneXSimulator\runtime\`
  - Existing files in `%LOCALAPPDATA%\OneXSimulator\bin\1.1.0\` are preserved across restarts (including user-replaced Qt DLLs). To force a clean re-extraction of the embedded payload without deleting user runtime data, run:

```powershell
.\OneXSimulator-1.1.0-x64.exe --repair-payload
```

(`--reset-payload` is an alias for `--repair-payload`.)
