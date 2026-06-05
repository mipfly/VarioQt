#ifndef CHAMFERUTILS_H
#define CHAMFERUTILS_H

#include <QVector>
#include <QPainter>
#include <QPainterPath>
#include "GlobalDefines.h"

// One chamfered corner of the device screen projected into widget-local coordinates.
// Portrait 300x400: TL + TR (size 21 px, 45°).
struct LocalChamfer {
    enum Corner { TL, TR, BL, BR } corner;
    int topX  = 0;   // entry on top edge  (TL, TR)
    int sideY = 0;   // exit  on side edge (all)
    int botX  = 0;   // entry on bottom edge (BL, BR)
};

namespace ChamferUtils {

// Convert device screen chamfers to widget-local pixel coordinates.
// wx, wy = widget position on screen; W, H = widget size.
// In portrait the chamfers are at TL+TR (top edge); in landscape they are at TL+BL (left edge).
// Returns only the chamfers whose cut zone overlaps this widget.
inline QVector<LocalChamfer> computeLocalChamfers(int wx, int wy, int W, int H,
                                                   bool landscapeMode = false)
{
    // In landscape the framebuffer is 400 wide × 300 tall (axes swapped vs portrait).
    const int sw    = landscapeMode ? LCD_HEIGHT : LCD_WIDTH;
    const int sh    = landscapeMode ? LCD_WIDTH  : LCD_HEIGHT;
    const int CSIZE = LCD_CHAMFER_SIZE;
    const int OFF   = 2;   // 2 px inward safety clearance

    QVector<LocalChamfer> result;
    auto clamp = [](int v, int lo, int hi) { return qMax(lo, qMin(hi, v)); };

    // TL corner — present in both orientations.
    // Portrait:  diagonal on top edge.  Landscape: diagonal on left edge.
    if (wx < CSIZE && wy < CSIZE) {
        int cut = (CSIZE - wx - wy) + OFF;
        LocalChamfer lc; lc.corner = LocalChamfer::TL;
        lc.topX = clamp(cut, 0, W); lc.sideY = clamp(cut, 0, H);
        result.push_back(lc);
    }
    // TR corner — portrait only (top-right of 300×400 screen).
    if (!landscapeMode && wx + W > sw - CSIZE && wy < CSIZE) {
        int topX = clamp((sw - CSIZE - wx + wy) - OFF, 0, W);
        LocalChamfer lc; lc.corner = LocalChamfer::TR;
        lc.topX = topX; lc.sideY = clamp(W - topX, 0, H);
        result.push_back(lc);
    }
    // BL corner — landscape only (bottom-left of 400×300 screen = physical top-left).
    if (landscapeMode && wx < CSIZE && wy + H > sh - CSIZE) {
        int botX = clamp((wy + H - sh + CSIZE - wx) + OFF, 0, W);
        LocalChamfer lc; lc.corner = LocalChamfer::BL;
        lc.botX = botX; lc.sideY = clamp(H - botX, 0, H);
        result.push_back(lc);
    }
    // BR corner — not physically present in either orientation; omitted.
    return result;
}

// Set a QPainter clip path matching the chamfer polygon.
// Call this at the start of paintEvent (before any drawing).
inline void applyClipPath(QPainter &painter, int W, int H,
                          const QVector<LocalChamfer> &lc)
{
    const LocalChamfer *tl = nullptr, *tr = nullptr,
                       *bl = nullptr, *br = nullptr;
    for (const LocalChamfer &c : lc) {
        switch (c.corner) {
        case LocalChamfer::TL: tl = &c; break;
        case LocalChamfer::TR: tr = &c; break;
        case LocalChamfer::BL: bl = &c; break;
        case LocalChamfer::BR: br = &c; break;
        }
    }
    QPainterPath clip;
    clip.moveTo(tl ? tl->topX : 0, 0);
    clip.lineTo(tr ? tr->topX : W, 0);
    if (tr) clip.lineTo(W, tr->sideY);
    clip.lineTo(W,  br ? br->sideY : H);
    if (br) clip.lineTo(br->botX, H);
    clip.lineTo(bl ? bl->botX : 0, H);
    if (bl) clip.lineTo(0, bl->sideY);
    if (tl) clip.lineTo(0, tl->sideY);
    clip.closeSubpath();
    painter.setClipPath(clip);
}

// Draw widget border as a chamfered polygon (replaces plain strokeRect/drawLine border).
// Chamfer intersections replace the corresponding sharp corners with diagonal lines.
inline void drawChamferedBorder(QPainter &painter, int W, int H,
                                const QVector<LocalChamfer> &lc)
{
    const LocalChamfer *tl = nullptr, *tr = nullptr,
                       *bl = nullptr, *br = nullptr;
    for (const LocalChamfer &c : lc) {
        switch (c.corner) {
        case LocalChamfer::TL: tl = &c; break;
        case LocalChamfer::TR: tr = &c; break;
        case LocalChamfer::BL: bl = &c; break;
        case LocalChamfer::BR: br = &c; break;
        }
    }
    QPainterPath path;
    path.moveTo(tl ? tl->topX : 0,     0);
    path.lineTo(tr ? tr->topX : W - 1, 0);
    if (tr) path.lineTo(W - 1, tr->sideY);
    path.lineTo(W - 1, br ? br->sideY : H - 1);
    if (br) path.lineTo(br->botX,  H - 1);
    path.lineTo(bl ? bl->botX : 0, H - 1);
    if (bl) path.lineTo(0, bl->sideY);
    path.lineTo(0, tl ? tl->sideY : 0);
    if (tl) path.lineTo(tl->topX, 0);
    path.closeSubpath();
    painter.drawPath(path);
}

// Minimum left-edge x for left-aligned text spanning rows [y, y+textH].
// Nudges text right to clear TL diagonal (x = topX − y) and BL diagonal.
// Returns the plain left margin (1) when no left-side chamfer overlaps.
inline int minLeftX(const QVector<LocalChamfer> &lc, int y, int textH, int H)
{
    int xMin = 0;
    for (const LocalChamfer &ch : lc) {
        if (ch.corner == LocalChamfer::TL && y < ch.sideY) {
            int xCham = qMax(0, ch.topX - y);
            if (xCham > xMin) xMin = xCham;
        }
        if (ch.corner == LocalChamfer::BL && y + textH > ch.sideY && H > ch.sideY) {
            int lyBot = qMin(y + textH, H);
            int xCham = ch.botX * (lyBot - ch.sideY) / (H - ch.sideY);
            if (xCham > xMin) xMin = xCham;
        }
    }
    return xMin + 1;
}

// Maximum right-edge x for right-aligned text spanning rows [y, y+textH].
// Nudges text left to clear TR diagonal (x = topX + y) and BR diagonal.
// Returns W−1 when no right-side chamfer overlaps.
inline int maxRightX(const QVector<LocalChamfer> &lc, int y, int textH, int W, int H)
{
    int xMax = W;
    for (const LocalChamfer &ch : lc) {
        if (ch.corner == LocalChamfer::TR && y < ch.sideY) {
            int xCham = ch.topX + y;
            if (xCham < xMax) xMax = xCham;
        }
        if (ch.corner == LocalChamfer::BR && y + textH > ch.sideY) {
            int lyBot = qMin(y + textH, H);
            int xCham = ch.botX + H - lyBot;
            if (xCham < xMax) xMax = xCham;
        }
    }
    return xMax - 1;
}

} // namespace ChamferUtils

#endif // CHAMFERUTILS_H
