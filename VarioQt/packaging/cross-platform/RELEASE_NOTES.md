# OneX Simulator 1.1.0 Release Notes

OneX Simulator 1.1.0 packages the final accepted VarioQt color implementation (`1dc8af940bc0f8dfba43f651e6b9218c6188acb7`) in a single cross-platform portable distribution:

- **Linux `x86_64` AppImage (`OneXSimulator-1.1.0-x86_64.AppImage`):** Accepted release (Qt 5.15.15, GLIBC >= 2.38, GLIBCXX >= 3.4.32).
- **Windows `x64` Standalone EXE (`OneXSimulator-1.1.0-x64.exe`):** Release candidate pending native Windows runtime validation (Qt 5.15.19, Windows audio unavailable).

## Key Changes Since 1.0.0

- **Complete COL-7 Graphical Widget Color Support:** Added XML color role support for `MapPlot` (`gliderColor`), `AirSpacePlot`/`AirspacePlot` (`violationColor`, `airspaceColor`, `gliderColor`), `FanetPlusPlot` (`trafficAboveColor`, `gliderColor`), `TaskPlot` (`waypointColor`, `trailColor`), `TrianglePlot` (`triangleColor`, `trailColor`), and `VerticalPlotUI`/`AltitudePlot` (`trailColor`), alongside `Compass`, `Navi`, `Vario`/`VarioScale`, `ThermalPlot`/`TermalCentering`, and `MagicBox` numeric/trigger colors.
- **ST7306 Monochrome Antialiasing Correction (COL-7D.2):** Disabled subpixel font antialiasing on ST7306 UI widgets, guaranteeing zero packed `red` and `warmWhite` pixels in `RBW mono` and `Physical Mono` modes.
- **Full XML Color Contract Compatibility:** Supports omitted `<colorMode>` and explicit `<colorMode>legacy</colorMode>`, `<colorMode>explicit</colorMode>`, `<colorMode>mono</colorMode>`, `black`/`white`/`red`/`warmWhite`, `extra2` precedence, and all V3 editor-exported profiles.
- **Windows x64 Standalone Portable Packaging (`SIM-W2` / `SIM-W3/W4`):** Cross-compiled with MXE `x86_64-w64-mingw32.shared` (GCC 15.3.0, Qt 5.15.19) and wrapped in a Win32 C11 self-extracting launcher importing only Windows OS DLLs (`KERNEL32.dll`, `msvcrt.dll`, `SHELL32.dll`, `USER32.dll`).
- **Shared Offline Resources and Portable Sessions:** Bundles Portugal RAW (`raw.log`), IGC replay (`2026-09-26-NO-LOCATION-1.IGC`), Serra da Estrela MBTiles (`portugal_serra_estrela.mbtiles`), historical Portugal airspace (`pt_asp_v1.txt`, simulation only), accepted UI profiles (`test.xml`, `testrbw.xml`, `default.xml`, `HDefault.xml`, `col9a-*.xml`), and six relative-path `.sim4.json` sessions.
