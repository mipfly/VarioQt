# Third-party notices and licensing scope

This file records the licensing scope of the VarioQt repository and the third-party
material it contains. It does not replace any notice in the source files. Every
existing copyright and licence notice stays where it is and remains authoritative
for the file that carries it. No copyright holder, author, date or permission is
stated here unless it is already recorded in the repository.

**Status: not cleared for public redistribution.** Section 4 lists the open items.

## 1. Repository licence

| Scope | SPDX identifier | Basis |
|---|---|---|
| Project-owned VarioQt source code, build files and scripts | `GPL-3.0-or-later` | the existing "Copyright (C) 2019 SC TechSwarm SRL" GPL-3.0-or-later notices (216 files), the 10 files with `SPDX-License-Identifier: GPL-3.0-or-later`, and the owner's licensing decision for the project |
| Files listed in sections 2 and 3 | as stated there | their own notices or licence files |

`LICENSE` is the unmodified GNU General Public License version 3 text
(SHA-256 `3972dc9744f6499f0f9b2dbf76696f2ae7ad8af9b23dde66d6af86c9dfb36986`).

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
| `VarioQt/xcsoar/` (`Compiler.h`, `Constants.hpp`, `FastTrig.hpp`, `Point2D.hpp`, `Trig.hpp`, `Util.hpp`, `Math/ARange.*`, `Math/Angle.*`) | "Copyright (C) 2000-2016 The XCSoar Project" (some files 2000-2015), with the XCSoar GPL notice; most files also carry the TechSwarm notice | `GPL-2.0-or-later` (compatible with the repository licence) | compatible; the XCSoar `AUTHORS` file the notices refer to is not included (condition C-VQ-1) |
| `VarioQt/LK8000OLC/ContestMgr.cpp`, `ContestMgr.h`, `PointGPS.h`, `Tools.cpp`, `Tools.h`, `Trace.cpp`, `Trace.h`, `Utils.cpp`, `Utils.h` | "LK8000 Tactical Flight Computer - WWW.LK8000.IT / Released under GNU/GPL License v.2 / See CREDITS.TXT file for authors and copyrights"; revision markers from 2010 (`Utils.cpp,v 8.17 2010/12/19`, `Utils.h,v 8.3 2010/12/16`); the files also carry the TechSwarm GPL-3.0-or-later notice | `GPL-2.0-only` as stated for the incorporated revision ("v.2" without "or later") | **unresolved publication blocker** (B-VQ-1) |
| `VarioQt/LK8000OLC/olc.cpp`, `olc.h`, `OlcManager.cpp`, `OlcManager.h` | TechSwarm notice only (`olc.*`) or no header (`OlcManager.*`); they use the LK8000 files above | `GPL-3.0-or-later` as project files | depends on B-VQ-1 |
| `VarioQt/Connectivity/xmodem.h` | "QkThings LICENSE Copyright (C) 2014 qkthings.com", GPL-3.0-or-later notice | `GPL-3.0-or-later` | compatible |
| `VarioQt/Connectivity/xmodem.cpp` | no header; XMODEM-CRC implementation that references a public description of the CRC routine | not determined | origin unconfirmed (C-VQ-2) |

**LK8000 (B-VQ-1).** The incorporated revision states GPL version 2 without the
"or later" option. Under GPLv2 section 9 this is GPL-2.0-only, which cannot be
combined into a work distributed under GPL-3.0-or-later. The current licence of
the LK8000 project was not used to infer otherwise. The referenced `CREDITS.TXT`
is not in the repository. The files are kept unchanged with all their notices.
Public distribution of VarioQt (source or binary) that includes them needs one of:
evidence that the incorporated code was available under "version 2 or later",
permission from the LK8000 copyright holders, or an owner decision to replace the
affected code in a separate functional milestone (owner decision OD-VQ-1).

## 3. Fonts, data and media

| Path | Origin | Licence (SPDX) | Status |
|---|---|---|---|
| `VarioQt/rescpy/resources/fonts/PixelOperator.ttf`, `PixelOperator8.ttf`, and the identical copies in `rescpy/resources/fonts/` | Pixel Operator by Jayvee Enaguas (HarvettFox96), per the font metadata | `OFL-1.1` | licence text `PixelOperator-LICENSE.txt` beside each copy (byte-identical to `VarioQt/Ui/Utils/BatteryRasterData/PixelOperator-LICENSE.txt`) |
| `VarioQt/Ui/Utils/BatteryRasterData/` | rasters derived from Pixel Operator | `OFL-1.1` for the font-derived data | see `PROVENANCE.md` and `PixelOperator-LICENSE.txt` there |
| `VarioQt/rescpy/resources/fonts/box-typography/` | Roboto Condensed, Barlow Condensed, DejaVu | `Apache-2.0`, `OFL-1.1`, DejaVu (Bitstream Vera) licence | see `PROVENANCE.md`, `RobotoCondensed-LICENSE.txt`, `BarlowCondensed-OFL.txt`, `DejaVu-copyright.txt` there |
| `VarioQt/rescpy/resources/fonts/analytics/` | DejaVu | DejaVu (Bitstream Vera) licence | see `PROVENANCE.md` and `LICENSE` there |
| `VarioQt/fonts/Arial{14,15,16,18,19,22,24,29,32,34,37}h.c` | bitmap fonts generated from "Arial" with BitFontCreator (2016), per their headers | not determined | **unresolved** (B-VQ-2) |
| `VarioQt/rescpy/resources/fonts/MipFlyArial{14,15,16,18,19}.otb` | bitmap fonts named after Arial; origin not recorded | not determined | **unresolved** (B-VQ-2) |
| `VarioQt/rescpy/airspace/*_asp_v1.txt` (29 files) | OpenAir airspace compilations credited in their headers to individual contributors and third-party sources; only `mk_asp_v1.txt` states "Released under GPL v3" | `GPL-3.0` stated for `mk_asp_v1.txt` only; the other 28 have no stated terms | **unresolved** (B-VQ-3); `mk_asp_v1.txt` compatible |
| `VarioQt/rescpy/` and `rescpy/` sounds (26 `.wav`), bitmaps, `soundm/` profiles, `ui.xml`, `defaultTask.mtk`; `compass0.png`, `compass-approved.png` | origin not recorded | not determined | owner confirmation required (C-VQ-3) |
| `*.ts` / `*.qm` translations | project translations | `GPL-3.0-or-later` (project-owned) | owner confirmation of contributor terms (C-VQ-3) |

**Arial bitmaps (B-VQ-2).** Arial is a proprietary typeface and a trademark of its
owner. Whether the bitmap renderings may be redistributed under the repository
licence is not established. The files are unchanged. Before public distribution
the owner must establish the right to redistribute them or decide to replace them
(owner decision OD-VQ-3).

**Airspace data (B-VQ-3).** The headers name contributors and sources but grant no
redistribution licence (except `mk_asp_v1.txt`). Some headers contain personal
contact data; they are not reproduced here. Public redistribution needs permission
or a decision to remove the data from the public tree (owner decision OD-VQ-4).

## 4. Open items

| Id | Item | Effect |
|---|---|---|
| B-VQ-1 | LK8000 GPL-2.0-only files | blocks public distribution of source and binaries |
| B-VQ-2 | Arial-derived bitmap fonts | blocks public distribution until rights are established |
| B-VQ-3 | airspace data without redistribution terms | blocks public distribution of those 28 files |
| C-VQ-1 | XCSoar `AUTHORS` file missing | add from the corresponding XCSoar release before publication |
| C-VQ-2 | `xmodem.cpp` origin | confirm authorship or third-party origin |
| C-VQ-3 | sounds, images, profiles, translations, `MipFlyRP/` | owner confirmation of origin |
| C-VQ-4 | binaries built from this repository link Qt 5.15 (LGPL-3.0) and glibc (LGPL) from the OneX SDK | distributors must meet those licences (see the OneX-SDK `LICENSING.md`) |
