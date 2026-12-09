# Native desktop foundation

> Test commands in this document run from an OneX-Tests staged workspace
> (`tools/stage_workspace.py` in OneX-Tests); the tests and their fixtures are
> not part of this repository.


Build outside the source tree using the installed native x86-64 Qt5:

```sh
mkdir -p /tmp/varioqt-desktop-build
cd /tmp/varioqt-desktop-build
qmake /path/to/VarioQt/VarioQt_Desktop.pro
make -j1
```

Prepare assets/configuration without starting the application:

```sh
/path/to/VarioQt/Desktop/run.sh --prepare-only /tmp/varioqt-desktop-build/VarioQtDesktop
```

The helper prints a private `/tmp` runtime and its `launch.sh`. A later controlled
launch can run that script, or call the helper without `--prepare-only`. Each
preparation uses fresh settings and copies the real UI/font/bitmap/sound assets;
large maps/terrain are optional and are not copied. Runtime data persists in that
private directory for inspection. No global host configuration is changed.

The default is HDefault.xml, a 400x300 logical QWidget using xcb at scale 1.
Q/W/E/R provide short button presses and A/S/D/F long presses. Physical acquisition,
logger sockets, Wi-Fi/BT policy, flashing, target updates and USB console actions
are disabled at their boundaries. The real sound mixer tries the default ALSA PCM,
falls back to null, and disables only PCM output if neither is usable.

The binary requires the private runtime environment prepared by the helper.
DocShooter and LOCAL_REPLAY are not enabled by this target. Without `--desktop-igc` this is the real no-data application. The native IGC
workflow below uses the same application and shared processing graph. The OneX
release target is separate and retains its existing behavior.

X11 must authorize the launching account. Grant it explicitly, for example
`xhost +SI:localuser:<launching-user>`.
Keep `DISPLAY` set for that server. The helper preserves an explicitly supplied
`XAUTHORITY`; when unset it remains unset with the private HOME, relying on the
existing local-user authorization. It does not need the desktop user's `.Xauthority` and
does not change X11 access controls. Do not use global `xhost +`.


## Native IGC workflow (DFT-1A)

Use the native `VarioQt_Desktop.pro` executable. OneX production Replay remains
blocked. The current workflow accepts only the two checksum-pinned recordings
under `UnitTests/Replay/fixtures`; it has no general file picker or seek. DFT-1C adds the speed selector described below.

From the repository root, with the binary built as above:

```sh
bash VarioQt/Desktop/run.sh \
  --layout VarioQt/UnitTests/DesktopIgc/fixtures/NaviFlight.xml \
  /tmp/varioqt-desktop-build/VarioQtDesktop \
  --desktop-igc "$PWD/VarioQt/UnitTests/Replay/fixtures/2026-09-26-NO-LOCATION-1.IGC"
```

The launcher copies the XML bytes unchanged to a fresh private `ui/` directory
and selects its basename through `Ui/uiFileName`. Existing landscape OneX layouts
and Web UI Editor exports can be supplied instead; no conversion occurs. DFT-1A
acceptance uses the 400x300 layout above. Existing portrait loading is unchanged.

The separate **Desktop IGC (silent)** tool window initially loads the recording.
Click **Play**, **Pause**, **Resume**, **Stop**, or **Load / Reload**. Stop clears
qualified measurements/histories and leaves the source explicitly invalid while
waiting for fresh data. Reload becomes possible only after registered resets
complete; it does not fabricate a LIVE fix or release LIVE effects. Click Reload,
wait for Ready, then Play to start again from the beginning. Buttons that do not
apply to the current state are disabled. Close the application to end the session.

The OneX screen and mappings are unchanged: Q/W/E/R are short buttons 1/2/3/4;
A/S/D/F are their long-button actions. W/E move previous/next page. A opens/closes
the existing menu. In landscape, E is menu Up and W is Down; R is Enter. These
keys are command emulation, not measured physical hold/release events. The existing
Simulator bridge remains separate and was not expanded for DFT-1A.

The default wind configuration remains 200 observations. These IGCs have 1-second
sampling, and a qualified estimate is not guaranteed. For the explicitly configured
wind/waypoint validation, prepare rather than immediately launch:

```sh
bash VarioQt/Desktop/run.sh --prepare-only \
  --layout VarioQt/UnitTests/DesktopIgc/fixtures/NaviFlight.xml \
  /tmp/varioqt-desktop-build/VarioQtDesktop \
  --desktop-igc "$PWD/VarioQt/UnitTests/Replay/fixtures/2026-09-26-NO-LOCATION-1.IGC"
```

Use the printed private runtime directory. Append this group to its private
`config/Techswarm/VarioQtDesktop.conf`:

```ini
[WindManager]
NumReadings=40
```

RMS (3.5), spread (80), smoothing and the production algorithm are unchanged.
This is an explicit test configuration, not a change to OneX/default settings.
The real September observations first qualify in the kernel probe at about
364 seconds with that window; repeated positions at 373–374 seconds retire
course and the estimate. The 300/420-second screenshots therefore miss it.
Do not infer wind availability before observing it. To capture that brief valid
interval in the complete application with all four Navi configurations:

```sh
python3 VarioQt/UnitTests/DesktopIgc/run_controls_test.py \
  /tmp/varioqt-desktop-build/VarioQtDesktop /tmp/dft1a-qualified-wind --wind-trace
```

This waits for the actual production estimator signal at 1x, captures, pauses,
checks the 175-pixel page, then stops. It does not supply wind to the model.

Optionally copy the existing `VarioQt/Sim/tasks/brazil.mtk` to that private
runtime's `defaultTask.mtk` **before** launch to test configured waypoint geometry.
This is a navigation test configuration, not the recorded flight's task identity;
no takeoff/start/progress/landing event is inferred. Without a valid configured
target Navi correctly omits waypoint/chevron indications. Run the printed
`launch.sh` (keep `DISPLAY`/X11 authorization for the laptop). Large maps/terrain,
physical telemetry, TAS/TEC and deferred Task/XC session semantics are not supplied
by an IGC recording.

Automated complete-application evidence (offscreen, actual widgets, 1x, two cycles):

```sh
python3 VarioQt/UnitTests/DesktopIgc/run_application_test.py \
  /tmp/varioqt-desktop-build/VarioQtDesktop /tmp/dft1a-evidence \
  --duration 420 --wind-readings 40 --configured-task
```

Output must be a fresh directory. Captures pause at recorded checkpoints, compare
model state across the pause and verify both Stop/reset cycles. This command is
for validation; ordinary launches do not change pages or stop automatically.


## Desktop playback speed (DFT-1C)

The existing IGC tool window now offers exactly **1× (default), 5× and 10×**.
Choose before Play, while playing or while paused. The selected speed survives
Stop/Reload in this application instance; a new launch defaults to 1×. Changing
speed settles the old clock slope and reanchors without changing source time,
observation identity/order, the recording cursor or processing histories. Pause
freezes source progress at every speed. Stop still clears flight data and waits
for reset acknowledgements before Reload. There is no seek, rewind or Replay audio.

For a visible launch from a separate account using an existing X11 session:

```sh
cd <varioqt-checkout>
DISPLAY=:0 XAUTHORITY=<desktop-user-home>/.Xauthority QT_QPA_PLATFORM=xcb \
  bash VarioQt/Desktop/run.sh \
  --layout VarioQt/UnitTests/DesktopIgc/fixtures/NaviFlight.xml \
  /tmp/onex-dft1a-build/VarioQtDesktop \
  --desktop-igc "$PWD/VarioQt/UnitTests/Replay/fixtures/2026-09-26-NO-LOCATION-1.IGC"
```

This reuses the session's existing credentials/access; it does not run `xhost`,
copy cookies or change file permissions. The binary can be rebuilt with qmake
against `VarioQt_Desktop.pro` in the existing native external build directory.

Click Play, then select 5× or 10× in the same tool window. The status reports the
selected rate, committed source milliseconds and observation count. Use W/E in
the LCD window to change pages; pause, change speed and resume to check continuity.
At 10× multiple source observations can be processed between screen paints; the
scheduler retains them all and catches up in bounded turns instead of skipping.
Wind availability depends on the unchanged estimator/settings and recording;
DFT-1A's private 40-reading configuration yields the brief September estimate at
source 364 s. Defaults remain unchanged.

Reproducible complete-application speed tests (fresh output directories):

```sh
python3 VarioQt/UnitTests/DesktopPlaybackSpeed/run_application.py \
  /tmp/onex-dft1a-build/VarioQtDesktop /tmp/dft1c-10x --rate 10 --duration 1800
python3 VarioQt/UnitTests/DesktopPlaybackSpeed/run_application.py \
  /tmp/onex-dft1a-build/VarioQtDesktop /tmp/dft1c-x11 --rate mixed --platform xcb
```

The test-only observer clicks actual controls, records every production model
observation and captures existing Navi/thermal pages. It is not part of the
application binary and never supplies flight values.

DEMO and Replay exist only in this Desktop/Simulator target; the OneX ARM build is LIVE-only (`build/simulation.pri` is not part of it).
