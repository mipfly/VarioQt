# Third-party notices and licensing scope

This file records the licensing scope of the VarioQt repository and the third-party
material it contains. It does not replace any notice in the source files. Every
existing copyright and licence notice stays where it is and remains authoritative
for the file that carries it. No copyright holder, author, date or permission is
stated here unless it is recorded in the repository or in the cited upstream source.

**Status: not legally cleared for redistribution.** Section 4 lists the open items. The owner
decided to publish the repository with those items disclosed; that decision is not legal
clearance and grants no third-party right.

## 1. Repository licence

| Scope | SPDX identifier | Basis |
|---|---|---|
| Project-owned VarioQt source code, build files and scripts | `GPL-3.0-or-later` | the existing "Copyright (C) 2019 SC TechSwarm SRL" GPL-3.0-or-later notices (216 files), the 10 files with `SPDX-License-Identifier: GPL-3.0-or-later`, and the owner's licensing decision for the project |
| Files listed in sections 2 and 3 | as stated there | their own notices or licence files |

`LICENSE` is the unmodified GNU General Public License version 3 text
(SHA-256 `3972dc9744f6499f0f9b2dbf76696f2ae7ad8af9b23dde66d6af86c9dfb36986`).
The initial commit of the GitHub repository added a GNU Affero General Public License
version 3 template as `LICENSE`. The owner confirmed `GPL-3.0-or-later` instead (OD-GH-4);
the AGPL template remains only in that historical commit.

Copyright in project-owned files belongs to SC TechSwarm SRL where the file says
so, and otherwise to the authors recorded in the Git history. SPDX identifiers are
given in this file instead of being inserted into the source files.

**Files without a header.** 456 of the 692 `.c/.cpp/.h/.hpp` files carry no
copyright or licence header in their first lines (by directory: `Ui` 132, `Menu`
59, `Avionics` 55, `Utils` 25, `Application` 25, `Demo` 17, `Hardware` 16, the
rest smaller; the list also includes `MipFlyRP/` and `VarioQt/fonts/`). Except for
the files named in sections 2 and 3, they are treated as project-owned and covered
by the repository licence. This attribution rests on the Git history and on the
owner's decision; the copyright holder of each file has not been confirmed
individually (owner decision OD-VQ-2). No headers were added.

## 2. Third-party source code

| Path | Origin and notice | Licence (SPDX) | Status |
|---|---|---|---|
| `VarioQt/xcsoar/` (`Compiler.h`, `Math/ARange.*`, `Math/Angle.*`, `Math/Constants.hpp`, `Math/FastTrig.hpp`, `Math/Point2D.hpp`, `Math/Trig.hpp`, `Math/Util.hpp`) | XCSoar, "Copyright (C) 2000-2016 The XCSoar Project" (some files 2000-2015) with the XCSoar GPL notice; most files also carry the TechSwarm notice. Closest upstream revision: XCSoar commit `300345b368a8f11a43f247624aa4c4547bf30cf3` (2016-08-12), `src/` | `GPL-2.0-or-later` (stated in every file: "either version 2 of the License, or (at your option) any later version") | compatible; `VarioQt/xcsoar/AUTHORS` is the unmodified `AUTHORS` file of that revision, which the notices refer to |
| `VarioQt/LK8000OLC/ContestMgr.cpp`, `ContestMgr.h`, `PointGPS.h`, `Tools.cpp`, `Tools.h`, `Trace.cpp`, `Trace.h`, `Utils.cpp`, `Utils.h` | LK8000, "LK8000 Tactical Flight Computer - WWW.LK8000.IT / Released under GNU/GPL License v.2 / See CREDITS.TXT file for authors and copyrights"; the files also carry the TechSwarm GPL-3.0-or-later notice. Upstream source: LK8000 commit `d076a12fbae6ad617f36e2da98802bdd6c584a24` (2011-03-16, "New OLC engine integrated"), `Common/Utils/TestContest/src/`; authored there by Mateusz Pusz (OLC engine), `Utils.*` carrying the LK8000 revision markers of 2010 | `GPL-2.0-or-later`: the `CREDITS.TXT` named by each file's notice states, at that revision, "either version 2 of the License, or (at your option) any later version" | compatible; `VarioQt/LK8000OLC/CREDITS.TXT` is the unmodified `CREDITS.TXT` of that revision |
| `VarioQt/LK8000OLC/olc.cpp`, `olc.h`, `OlcManager.cpp`, `OlcManager.h` | TechSwarm notice only (`olc.*`) or no header (`OlcManager.*`); they use the LK8000 files above | `GPL-3.0-or-later` as project files | compatible |
| `VarioQt/Connectivity/xmodem.h` | "QkThings LICENSE Copyright (C) 2014 qkthings.com", GPL-3.0-or-later notice | `GPL-3.0-or-later` | compatible |
| `VarioQt/Connectivity/xmodem.cpp` | modified copy of QkThings `qkloader` `efm32_loader/xmodem.cpp` (repository `github.com/qkthings/qkloader`, last change `0028f8d85bb7b516ae70b43568f533811dec189e`, 2014-09-23), whose header reads "QkThings LICENSE ... Copyright (C) 2014 <http://qkthings.com>" with the GPL-3.0-or-later notice; the VarioQt copy has project modifications | `GPL-3.0-or-later` | compatible; the unmodified upstream header is restored at the top of the file, followed by a note that the file was modified for VarioQt (C-VQ-5); `VarioQt/Connectivity/QKTHINGS-LICENSE.txt` is the unmodified `LICENSE` file of `qkloader` |

**LK8000.** Each LK8000 file says "Released under GNU/GPL License v.2" and refers
for authors and copyrights to `CREDITS.TXT`. That file, at the source revision
(and since the first LK8000 revision of 2010-12-15), names the LK8000 copyright
holders and the XCSoar authors and grants "version 2 of the License, or (at your
option) any later version". The code is therefore used under GPL version 3 as part
of VarioQt, as that option allows. The later upstream relabelling of 2021 ("v.2 or
later") was not relied upon. The files are unchanged.

## 3. Fonts, data and media

| Path | Origin | Licence (SPDX) | Status |
|---|---|---|---|
| `VarioQt/rescpy/resources/fonts/PixelOperator.ttf`, `PixelOperator8.ttf`, and the identical copies in `rescpy/resources/fonts/` | Pixel Operator by Jayvee Enaguas (HarvettFox96), per the font metadata | `OFL-1.1` | licence text `PixelOperator-LICENSE.txt` beside each copy (byte-identical to `VarioQt/Ui/Utils/BatteryRasterData/PixelOperator-LICENSE.txt`) |
| `VarioQt/Ui/Utils/BatteryRasterData/` | rasters derived from Pixel Operator | `OFL-1.1` for the font-derived data | see `PROVENANCE.md` and `PixelOperator-LICENSE.txt` there |
| `VarioQt/rescpy/resources/fonts/box-typography/` | Roboto Condensed, Barlow Condensed, DejaVu | `Apache-2.0`, `OFL-1.1`, DejaVu (Bitstream Vera) licence | see `PROVENANCE.md`, `RobotoCondensed-LICENSE.txt`, `BarlowCondensed-OFL.txt`, `DejaVu-copyright.txt` there |
| `VarioQt/rescpy/resources/fonts/analytics/` | DejaVu | DejaVu (Bitstream Vera) licence | see `PROVENANCE.md` and `LICENSE` there |
| `VarioQt/fonts/Arial{14,15,16,18,19,22,24,29,32,34,37}h.c` | bitmap tables rendered from the typeface "Arial" with BitFontCreator Latin v3.2 on 2016-08-30, per their headers; the source font file and its licence are not recorded | not determined | **unresolved** (B-VQ-2) |
| `VarioQt/rescpy/resources/fonts/MipFlyArial{14,15,16,18,19}.otb` | glyph-for-glyph conversions of the 14-19 px tables above into bitmap OpenType (2026), per the commit that added them; family names "MipFly Arial N", no copyright string | not determined | **unresolved** (B-VQ-2) |
| airspace datasets | not included: the 29 bundled OpenAir files were excluded from this repository and its published history by owner decision (OD-VQ-4); users supply their own files | — | excluded |
| `VarioQt/rescpy/resources/sounds/` and `rescpy/resources/sounds/` (13 `.wav`, identical in both trees) | original project material: audio created by the original VarioQt author (owner confirmation, R5-GH1B.3.1) | `GPL-3.0-or-later` (project-owned) | confirmed |
| `VarioQt/rescpy/resources/bmp/` and `rescpy/resources/bmp/` (13 interface icons) | original project material: icons created by the original VarioQt author (owner confirmation, R5-GH1B.3.1) | `GPL-3.0-or-later` (project-owned) | confirmed |
| `compass0.png`, `compass-approved.png` | original project material: layout diagrams created by the original VarioQt author (owner confirmation, R5-GH1B.3.1) | `GPL-3.0-or-later` (project-owned) | confirmed |
| `soundm/` profiles, `ui.xml`, `defaultTask.mtk` (both trees) | original project material: project configuration (owner confirmation, R5-GH1B.4) | `GPL-3.0-or-later` (project-owned) | confirmed |
| `*.ts` / `*.qm` translations | original project material: project translations (owner confirmation, R5-GH1B.4) | `GPL-3.0-or-later` (project-owned) | confirmed |
| `MipFlyRP/` | original project material: replay tool source without file headers (owner confirmation, R5-GH1B.4) | `GPL-3.0-or-later` (project-owned) | confirmed |

**Arial bitmaps (B-VQ-2).** Arial is a Monotype typeface and trademark. The
bitmaps are rasterised glyph data taken from an Arial font file, not ordinary
rendered text. Microsoft's font redistribution FAQ states that the fonts supplied
with Windows may not be converted to other formats, "including bitmap formats",
or redistributed. Unless a licence covering the conversion and redistribution is
shown, the files are not cleared. The files are unchanged (owner decision OD-VQ-3).

**Airspace data (B-VQ-3).** Resolved for this publication by exclusion: no airspace
dataset is present in the repository or reachable in its history. Airspace parsing,
rendering and menus are unchanged and work with user-supplied OpenAir files.

## 4. Open items

| Id | Item | Effect |
|---|---|---|
| B-VQ-2 | Arial-derived bitmap fonts | blocks public distribution until rights are established or the fonts are replaced |
| C-VQ-4 | binaries built from this repository link Qt 5.15 (modules core, gui, widgets, network, bluetooth, serialport, sql, dbus; LGPL-3.0 or GPL), glibc and libstdc++ from the OneX SDK, and libgpiod | binary distributors must meet those licences (see the OneX-SDK `LICENSING.md`); source publication is not affected |

Resolved: B-VQ-1 (LK8000, `GPL-2.0-or-later` established), C-VQ-1 (XCSoar
`AUTHORS` added), C-VQ-2 (`xmodem.cpp` origin established), C-VQ-5 (QkThings notice
restored in `xmodem.cpp`), B-VQ-3 (airspace datasets excluded from this publication); C-VQ-3 (sounds, icons, diagrams, sound
profiles, `ui.xml`, `defaultTask.mtk`, translations and `MipFlyRP/` confirmed by the owner
as original project material).
