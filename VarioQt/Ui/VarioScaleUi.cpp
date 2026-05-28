#include "VarioScaleUi.h"

#include <cmath>

#include <QDebug>
#include <QPainter>
#include <QPainterPath>

#include "Ui/Utils/PixelStr.h"

inline int fractionOf(int value, int numerator, int denominator) {
    return int(double(value) * (double(numerator) / denominator));
}

VarioScaleUi::VarioScaleUi(UiElementDescriptor uiDescriptor, QWidget *parent) : BasicUiElement(parent)
{
    mUiElementDescriptor = uiDescriptor;
    move(mUiElementDescriptor.possition);
    resize(uiDescriptor.with,mUiElementDescriptor.height);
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
}

void VarioScaleUi::paintEvent(QPaintEvent *event) {
    Q_UNUSED (event)
    QPainter painter(this);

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
    painter.drawRoundedRect(x, 0, barWidth, (height() - 1), 5, 5);
    painter.setPen(QPen(QBrush("black"),1));

    for (int i = 1; i < 10; i++) {
        int y = i * mStep;
        painter.drawLine(i == 5 ? x : x + barWidth/2, y, x + barWidth, y);
    }

    if (mBarHeight != 0) {
        painter.fillRect(x, mStart, 2 * barWidth / 3, mBarHeight, Qt::black);
    }

    if (!mTextVisible) {
        // Bar-only mode: nothing more to draw
        return;
    }

    // ── Text labels and triangles (standard mode only) ────────────────────

    PixelStr::drawStr(x-1, 1, QString::number(mAverageMax.value(),'f',1), mFontSizeLargeText, painter, Qt::AlignRight);
    PixelStr::drawStr(x-1, (mFontSizeSmallText) + 1, "Max", mFontSizeSmallText, painter, Qt::AlignRight);

    PixelStr::drawStr(x-1, (height()/2)-mFontSizeAverage, QString::number(mAverage.value(),'f',1), mFontSizeAverage, painter, Qt::AlignRight);
    PixelStr::drawStr(x-1, (height()/2), mUiElementDescriptor.unit, mFontSizeSmallText, painter, Qt::AlignRight);

    PixelStr::drawStr(x-1, height()-((mFontSizeSmallText)*2), QString::number(mAverageMin.value(),'f',1), mFontSizeLargeText, painter, Qt::AlignRight);
    PixelStr::drawStr(x-1, height()-(mFontSizeSmallText), "Min", mFontSizeSmallText, painter, Qt::AlignRight);

    // ── Climb / sink average triangles ───────────────────────────────────
    // Right-pointing triangle polygon: {0,-5}, {6,0}, {0,5}
    // Translated to (width-8, height/2), then offset vertically by
    // value * -mStep  (positive climb → moves up, negative sink → moves down).

    QPolygon triangle;
    triangle.append(QPoint(0,-5));
    triangle.append(QPoint(6,0));
    triangle.append(QPoint(0,5));

    QBrush fillbrush;
    fillbrush.setColor(Qt::black);
    fillbrush.setStyle(Qt::SolidPattern);

    QPainterPath trianglePath;
    trianglePath.addPolygon(triangle);

    float climbAvg = passAverageClimb().value();
    if (!std::isnan(climbAvg) && climbAvg < 10)
    {
        QPainterPath trianglePathMax;
        trianglePathMax = trianglePath.translated(width()-8, height()/2);
        trianglePathMax.translate(0, climbAvg * -mStep);
        painter.fillPath(trianglePathMax, fillbrush);
    }

    float sinkAvg = passAverageSink().value();
    if (!std::isnan(sinkAvg) && sinkAvg > -10)
    {
        QPainterPath trianglePathMin;
        trianglePathMin = trianglePath.translated(width()-8, height()/2);
        trianglePathMin.translate(0, sinkAvg * -mStep);
        painter.fillPath(trianglePathMin, fillbrush);
    }
}
