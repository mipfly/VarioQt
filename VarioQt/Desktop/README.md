# Native desktop foundation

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
DocShooter and LOCAL_REPLAY are not enabled by this target. This is a real no-data
application, not hardware emulation or an IGC Replay implementation. The OneX
release target is separate and retains its existing behavior.

X11 must authorize the launching account. For this host, Vio has already granted
`xhost +SI:localuser:build-user` access and tested `DISPLAY=:0` successfully.
Keep `DISPLAY` set for that server. The helper preserves an explicitly supplied
`XAUTHORITY`; when unset it remains unset with the private HOME, relying on the
existing local-user authorization. It does not need `/home/vio/.Xauthority` and
does not change X11 access controls. Do not use global `xhost +`.
