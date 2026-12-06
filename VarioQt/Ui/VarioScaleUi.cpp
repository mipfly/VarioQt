#include "VarioScaleUi.h"

#include <cmath>

#include <QDebug>
#include <QPainter>
#include <QPainterPath>

#include "Ui/Utils/PixelStr.h"
#include "Ui/Utils/BoxColourScheme.h"
#include "Ui/Utils/DisplayColors.h"
#include "Application/ApplicationManager.h"

inline int fractionOf(int value, int numerator, int denominator) {
    return int(double(value) * (double(numerator) / denominator));
}

// Draws the bar outline, replacing rounded arcs with device-chamfer diagonals
// wherever a physical screen chamfer intersects a bar corner.
static void drawBarOutline(QPainter &painter, int bx, int bw, int bh, int cr,
                           const BarCornerChamfer &tl, const BarCornerChamfer &tr,
                           const BarCornerChamfer &bl, const BarCornerChamfer &br)
{
    const int trStart = tr.active ? qMax(tr.px, bx) : -1;
    const bool sharpTL = (trStart != -1 && trStart <= bx + cr) && !tl.active;

    QPainterPath path;

    // Entry point on left/top edge
    if (tl.active) {
        path.moveTo(bx, tl.py);       // left edge at TL chamfer entry
        path.lineTo(tl.px, 0);        // TL diagonal → top edge
    } else if (sharpTL) {
        path.moveTo(bx, 0);           // sharp TL corner (no room for arc)
    } else {
        path.moveTo(bx + cr, 0);      // TL arc handled at path end
    }

    // Top edge + TR corner
    if (tr.active) {
        path.lineTo(trStart, 0);
        path.lineTo(bx + bw, tr.py);  // TR diagonal → right edge
    } else {
        path.lineTo(bx + bw - cr, 0);
        path.arcTo(bx + bw - 2*cr, 0, 2*cr, 2*cr, 90, -90);
    }

    // Right edge + BR corner
    if (br.active) {
        path.lineTo(bx + bw, br.py);
        path.lineTo(br.px, bh);
    } else {
        path.lineTo(bx + bw, bh - cr);
        path.arcTo(bx + bw - 2*cr, bh - 2*cr, 2*cr, 2*cr, 0, -90);
    }

    // Bottom edge + BL corner
    if (bl.active) {
        path.lineTo(bl.px, bh);
        path.lineTo(bx, bl.py);
    } else {
        path.lineTo(bx + cr, bh);
        path.arcTo(bx, bh - 2*cr, 2*cr, 2*cr, 270, -90);
    }

    // Left edge + TL corner
    if (tl.active) {
        path.lineTo(bx, tl.py);
    } else if (sharpTL) {
        path.lineTo(bx, 0);
    } else {
        path.lineTo(bx, cr);
        path.arcTo(bx, 0, 2*cr, 2*cr, 180, -90);
    }

    path.closeSubpath();
    painter.drawPath(path);
}

VarioScaleUi::VarioScaleUi(UiElementDescriptor uiDescriptor, QWidget *parent) : BasicUiElement(parent)
{
    mUiElementDescriptor = uiDescriptor;
    move(mUiElementDescriptor.possition);
    resize(uiDescriptor.with,mUiElementDescriptor.height);
}

void VarioScaleUi::recomputeChamfers()
{
    const int wx   = pos().x();
    const int wy   = pos().y();
    const int W    = width();
    const int H    = height();

    mLocalChamfers = ChamferUtils::computeLocalChamfers(wx, wy, W, H,
                                                        ApplicationManager::instance().landscapeMode());

    // Bar rect in widget-local coords
    const int bw = mTextVisible ? mBarWidth : (W - 2);
    const int bx = W - bw - 1;
    const int bh = H - 1;

    mBarTL = mBarTR = mBarBL = mBarBR = BarCornerChamfer();

    for (int i = 0; i < mLocalChamfers.size(); ++i) {
        const LocalChamfer &ch = mLocalChamfers[i];
        if (ch.corner == LocalChamfer::TR && ch.topX < bx + bw) {
            int topX  = qMax(ch.topX, bx);
            int denom = W - ch.topX;
            int rightY = denom > 0 ? ch.sideY * (bx + bw - ch.topX) / denom : 0;
            mBarTR.active = true;
            mBarTR.px = topX;
            mBarTR.py = qMin(rightY, bh);
        } else if (ch.corner == LocalChamfer::TL && ch.topX > bx) {
            int topX  = qMin(ch.topX, bx + bw);
            int leftY = ch.topX > 0 ? ch.sideY * (ch.topX - bx) / ch.topX : 0;
            mBarTL.active = true;
            mBarTL.px = topX;
            mBarTL.py = qMin(leftY, bh);
        }
        // BL/BR not present on portrait 300x400
    }

    // Min y for Max text block — nudge down to clear any top chamfer
    mMaxTextY = 1;
    if (mTextVisible && !mLocalChamfers.isEmpty()) {
        const int xr = bx - 1;
        QString sv = "-1.0";
        QString sl = "Max";
        int tw   = qMax(PixelStr::strWidth(sv, mFontSizeLargeText),
                        PixelStr::strWidth(sl, mFontSizeSmallText));
        int xLeft = qMax(0, xr - tw);
        for (int i = 0; i < mLocalChamfers.size(); ++i) {
            const LocalChamfer &ch = mLocalChamfers[i];
            int yCham = 0;
            if (ch.corner == LocalChamfer::TL && xLeft < ch.topX && ch.topX > 0)
                yCham = ch.sideY * (ch.topX - xLeft) / ch.topX;
            else if (ch.corner == LocalChamfer::TR && xLeft > ch.topX && W > ch.topX)
                yCham = ch.sideY * (xLeft - ch.topX) / (W - ch.topX);
            if (yCham > mMaxTextY) mMaxTextY = yCham + 1;
        }
    }

    // Max y-end for Min text block (no bottom chamfers on portrait, stays H)
    mMinTextEndY = H;
}

void VarioScaleUi::moveEvent(QMoveEvent *event)
{
    Q_UNUSED(event)
    recomputeChamfers();
}

void VarioScaleUi::processVerticalSpeed(Speed vSpeed)
{
    mVerticalSpeed = vSpeed;
    mAverage = passAverage();
    mAverageMax = passAverageMax();
    mAverageMin = passAverageMin();

    mBarHeight = 0;
    int cmps = vSpeed.value() * 100;
    mCmps = cmps;
    int total = 5 * mStep;
    if (cmps > 0) {
        if (cmps < 500) {
            mBarHeight = fractionOf(total, cmps, 500);
            mStart = total - mBarHeight;
        } else if (cmps < 1000) {
            mBarHeight = total - fractionOf(total, cmps-500, 500) + 1;
            mStart = 0;
        }
    } else if (cmps < 0) {
        if (cmps > -500) {
            mBarHeight = fractionOf(total, cmps, -500) + 1;
            mStart = total;
        } else if (cmps > -1000) {
            mBarHeight = total - fractionOf(total, cmps+500, -500);
            mStart = 2 * total - mBarHeight;
        }
    }
    update();
}

void VarioScaleUi::resizeEvent(QResizeEvent *event) {
    Q_UNUSED (event)
    int hgt = height();
    int wdt = width();

    if (hgt < 80) hgt = 80;

    int sizeStepHeight = hgt - hgt % 10;

    switch (sizeStepHeight) {
    case 80:
        mFontSizeLargeText = 14;
        mFontSizeSmallText = 14;
        mFontSizeAverage = 14;
        break;
    case 90:
        mFontSizeLargeText = 15;
        mFontSizeSmallText = 15;
        mFontSizeAverage = 15;
        break;
    case 100:
        mFontSizeLargeText = 16;
        mFontSizeSmallText = 15;
        mFontSizeAverage = 16;
        break;
    case 110:
        mFontSizeLargeText = 16;
        mFontSizeSmallText = 15;
        mFontSizeAverage = 16;
        break;
    case 120:
        mFontSizeLargeText = 16;
        mFontSizeSmallText = 15;
        mFontSizeAverage = 18;
        break;
    case 130:
        mFontSizeLargeText = 18;
        mFontSizeSmallText = 16;
        mFontSizeAverage = 19;
        break;
    case 140:
        mFontSizeLargeText = 19;
        mFontSizeSmallText = 18;
        mFontSizeAverage = 22;
        break;
    case 150:
        mFontSizeLargeText = 22;
        mFontSizeSmallText = 18;
        mFontSizeAverage = 24;
        break;
    default:
        mFontSizeLargeText = 22;
        mFontSizeSmallText = 16;
        mFontSizeAverage = 29;
        break;
    }

    mStep = (height()/10);
    mBarWidth = width()/2.5;

    /*
     * Determine whether all text labels fit in the area to the left of the bar.
     *
     * Text area width  = total width - bar width - 2  (1 px gap + 1 px bar border)
     *
     * Widest string candidates:
     *   - A signed value like "-1.0" at mFontSizeAverage  (centre row, largest font)
     *   - Same value string at mFontSizeLargeText          (top / bottom rows)
     *   - The unit string (e.g. "ft/min") at mFontSizeSmallText
     * We add 2 px as a margin between the rightmost glyph and the bar border.
     *
     * If the text area is too narrow, mTextVisible is set false.  paintEvent
     * then draws only the bar, expanded to fill the full widget width.
     */
    int stdBarWidth   = int(width() / 2.5);
    int textAreaWidth = width() - stdBarWidth - 2;
    QString sampleValue("-1.0");
    int minTextWidth  = qMax(PixelStr::strWidth(sampleValue, mFontSizeLargeText),
                            qMax(PixelStr::strWidth(sampleValue, mFontSizeAverage),
                                 PixelStr::strWidth(mUiElementDescriptor.unit, mFontSizeSmallText))) + 2;
    mTextVisible = (textAreaWidth >= minTextWidth);

    if ((hgt != height()) || (wdt != width())) resize(wdt, hgt);

    recomputeChamfers();
}

void VarioScaleUi::paintEvent(QPaintEvent *event) {
    Q_UNUSED (event)
    QPainter painter(this);

    // Clip to the chamfer polygon so no pixels stray into the cut corners
    if (!mLocalChamfers.isEmpty())
        ChamferUtils::applyClipPath(painter, width(), height(), mLocalChamfers);

    painter.setPen(QPen(QBrush("black"),1));

    if (mUiElementDescriptor.border) painter.drawRect(0,0,width()-1,height()-1);

    drawBar(painter);
}

void VarioScaleUi::drawBar(QPainter &painter) {

    /*
     * In bar-only mode the bar expands to fill the full widget width (minus
     * 1 px on each side for the rounded-rect border pen).  The text area x
     * position and all label drawing are skipped entirely.
     */
    int barWidth = mTextVisible ? mBarWidth : (width() - 2);
    int x = width() - barWidth - 1;

    painter.setPen(QPen(QBrush("black"),2));
    drawBarOutline(painter, x, barWidth, height() - 1, 5,
                   mBarTL, mBarTR, mBarBL, mBarBR);
    painter.setPen(QPen(QBrush("black"),1));

    for (int i = 1; i < 10; i++) {
        int y = i * mStep;
        painter.drawLine(i == 5 ? x : x + barWidth/2, y, x + barWidth, y);
    }

    if (mBarHeight != 0) {
        const QColor barColor = mCmps > 0
            ? BoxColours::resolveIndicatorColor(mUiElementDescriptor.climbColor, mUiElementDescriptor.colourPanel,
                                                mUiElementDescriptor.colorMode, true)
            : BoxColours::resolveIndicatorColor(mUiElementDescriptor.sinkColor, mUiElementDescriptor.colourPanel,
                                                mUiElementDescriptor.colorMode, false);
        painter.fillRect(x, mStart, 2 * barWidth / 3, mBarHeight, barColor);
    }

    if (!mTextVisible) {
        // Bar-only mode: nothing more to draw
        return;
    }

    const QColor maxCol = BoxColours::resolveIndicatorColor(
        mUiElementDescriptor.maxColor, mUiElementDescriptor.colourPanel, mUiElementDescriptor.colorMode);
    const QColor avgCol = BoxColours::resolveIndicatorColor(
        mUiElementDescriptor.avgColor, mUiElementDescriptor.colourPanel, mUiElementDescriptor.colorMode);
    const QColor minCol = BoxColours::resolveIndicatorColor(
        mUiElementDescriptor.minColor, mUiElementDescriptor.colourPanel, mUiElementDescriptor.colorMode);
    const QPen savedPen = painter.pen();

    if (!optionalStatisticsAvailable()) {
        painter.setPen(QPen(maxCol));
        PixelStr::drawStr(x-1,mMaxTextY,"--",mFontSizeLargeText,painter,Qt::AlignRight);
        painter.setPen(QPen(avgCol));
        PixelStr::drawStr(x-1,height()/2,"--",mFontSizeAverage,painter,Qt::AlignRight);
        painter.setPen(QPen(minCol));
        PixelStr::drawStr(x-1,mMinTextEndY-mFontSizeLargeText,"--",mFontSizeLargeText,painter,Qt::AlignRight);
        painter.setPen(savedPen);
        return;
    }

    // ── Text labels and triangles (standard mode only) ────────────────────

    painter.setPen(QPen(maxCol));
    PixelStr::drawStr(x-1, mMaxTextY,                        QString::number(mAverageMax.value(),'f',1), mFontSizeLargeText, painter, Qt::AlignRight);
    PixelStr::drawStr(x-1, mMaxTextY + mFontSizeSmallText,   "Max",                                       mFontSizeSmallText, painter, Qt::AlignRight);

    painter.setPen(QPen(avgCol));
    PixelStr::drawStr(x-1, (height()/2)-mFontSizeAverage, QString::number(mAverage.value(),'f',1), mFontSizeAverage, painter, Qt::AlignRight);
    PixelStr::drawStr(x-1, (height()/2), mUiElementDescriptor.unit, mFontSizeSmallText, painter, Qt::AlignRight);

    painter.setPen(QPen(minCol));
    PixelStr::drawStr(x-1, mMinTextEndY - 2*mFontSizeSmallText, QString::number(mAverageMin.value(),'f',1), mFontSizeLargeText, painter, Qt::AlignRight);
    PixelStr::drawStr(x-1, mMinTextEndY -   mFontSizeSmallText, "Min",                                       mFontSizeSmallText, painter, Qt::AlignRight);
    painter.setPen(savedPen);

    // ── Climb / sink average triangles ───────────────────────────────────
    // Right-pointing triangle polygon: {0,-5}, {6,0}, {0,5}
    // Translated to (width-8, height/2), then offset vertically by
    // value * -mStep  (positive climb → moves up, negative sink → moves down).

    QPolygon triangle;
    triangle.append(QPoint(0,-5));
    triangle.append(QPoint(6,0));
    triangle.append(QPoint(0,5));

    QBrush fillbrush;
    fillbrush.setStyle(Qt::SolidPattern);

    QPainterPath trianglePath;
    trianglePath.addPolygon(triangle);

    float climbAvg = passAverageClimb().value();
    if (!std::isnan(climbAvg) && climbAvg < 10)
    {
        fillbrush.setColor(maxCol);
        QPainterPath trianglePathMax;
        trianglePathMax = trianglePath.translated(width()-8, height()/2);
        trianglePathMax.translate(0, climbAvg * -mStep);
        painter.fillPath(trianglePathMax, fillbrush);
    }

    float sinkAvg = passAverageSink().value();
    if (!std::isnan(sinkAvg) && sinkAvg > -10)
    {
        fillbrush.setColor(minCol);
        QPainterPath trianglePathMin;
        trianglePathMin = trianglePath.translated(width()-8, height()/2);
        trianglePathMin.translate(0, sinkAvg * -mStep);
        painter.fillPath(trianglePathMin, fillbrush);
    }
}
