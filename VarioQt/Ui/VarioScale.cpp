#include "VarioScale.h"

#include <cmath>

#include <QDebug>
#include <QPainter>

#include "Ui/Utils/PixelStr.h"

inline int fractionOf(int value, int numerator, int denominator) {
    return int(double(value) * (double(numerator) / denominator));
}

VarioScale::VarioScale(UiElementDescriptor uiDescriptor, QWidget *parent) : BasicUiElement(parent)
{
    mUiElementDescriptor = uiDescriptor;
    move(mUiElementDescriptor.possition);
    resize(uiDescriptor.with,mUiElementDescriptor.height);

    connect(&AircraftManager::instance().aircraft,
            &Aircraft::verticalSpeedChanged,
            this,
            &VarioScale::processVerticalSpeed);
}

void VarioScale::processVerticalSpeed(Speed vSpeed)
{
    mVerticalSpeed = vSpeed;
    mAverage = VarioAverageManager::instance().average();
    mAverageMax = VarioAverageManager::instance().averageMax();
    mAverageMin = VarioAverageManager::instance().averageMin();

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

void VarioScale::resizeEvent(QResizeEvent *event) {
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

    if ((hgt != height()) || (wdt != width())) resize(wdt, hgt);
}

void VarioScale::paintEvent(QPaintEvent *event) {
    Q_UNUSED (event)
    QPainter painter(this);

    if (mUiElementDescriptor.unit == "ft/min") {
        mVarioValueMax = mAverageMax.toFeetsPerMinute();
        mVarioValueAvg = mAverage.toFeetsPerMinute();
        mVarioValueMin = mAverageMin.toFeetsPerMinute();
    } else {
        mUiElementDescriptor.unit = "m/s";
        mVarioValueMax = mAverageMax.value();
        mVarioValueAvg = mAverage.value();
        mVarioValueMin = mAverageMin.value();
    }

    painter.setPen(QPen(QBrush("black"),1));

    mUiElementDescriptor.border = true;
    if (mUiElementDescriptor.border) painter.drawRect(0,0,width()-1,height()-1);

    drawBar(painter);
}

void VarioScale::drawBar(QPainter &painter) {

    painter.setPen(QPen(QBrush("black"),2));
    int x = width() - mBarWidth - 1;
    painter.drawRoundedRect(x, 0, mBarWidth, (height() - 1) , 5, 5);
    painter.setPen(QPen(QBrush("black"),1));

    for (int i=1; i < 10; i++) {
        int y = i * mStep;
        painter.drawLine(i == 5 ? x : x + mBarWidth/2, y, x + mBarWidth, y);
    }

    if (mBarHeight != 0) {
        painter.fillRect(x, mStart, 2 * mBarWidth / 3, mBarHeight, Qt::black);
    }

    PixelStr::drawStr(x-1, 1, QString::number(mVarioValueMax,'f',1), mFontSizeLargeText, painter,Qt::AlignRight);
    PixelStr::drawStr(x-1, (mFontSizeSmallText) + 1, "Max", mFontSizeSmallText, painter,Qt::AlignRight);

    PixelStr::drawStr(x-1, (height()/2)-mFontSizeAverage, QString::number(mVarioValueAvg,'f',1), mFontSizeAverage, painter,Qt::AlignRight);
    PixelStr::drawStr(x-1, (height()/2), mUiElementDescriptor.unit, mFontSizeSmallText, painter,Qt::AlignRight);

    PixelStr::drawStr(x-1, height()-((mFontSizeSmallText)*2), QString::number(mVarioValueMin,'f',1), mFontSizeLargeText, painter,Qt::AlignRight);
    PixelStr::drawStr(x-1, height()-(mFontSizeSmallText), "Min", mFontSizeSmallText, painter,Qt::AlignRight);

    QPolygon triangle;
    triangle.append(QPoint(0,-5));
    triangle.append(QPoint(6,0));
    triangle.append(QPoint(0,5));

    QBrush fillbrush;
    fillbrush.setColor(Qt::black);
    fillbrush.setStyle(Qt::SolidPattern);

    QPainterPath trianglePath;
    trianglePath.addPolygon(triangle);


    float climbAvg = VarioAverageManager::instance().averageClimb().value();

    if(!std::isnan(climbAvg) && climbAvg < 10)
    {
        QPainterPath trianglePathMax;
        trianglePathMax = trianglePath.translated(width()-8,height()/2);
        trianglePathMax.translate(0,climbAvg * - mStep);
        painter.fillPath(trianglePathMax,fillbrush);
    }

    float sinkAvg = VarioAverageManager::instance().averageSink().value();

    if(!std::isnan(sinkAvg) && sinkAvg > -10)
    {
        QPainterPath trianglePathMin;
        trianglePathMin = trianglePath.translated(width()-8,height()/2);
        trianglePathMin.translate(0,sinkAvg * - mStep);
        painter.fillPath(trianglePathMin,fillbrush);
    }
}
