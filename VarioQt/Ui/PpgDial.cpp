#include "PpgDial.h"

#include <QPainter>
#include <QtMath>

#include "Ui/Utils/PixelStr.h"
#include "Avionics/AircraftManager.h"
#include "Avionics/PpgManager.h"

void PpgDial::drawRpmMarks(int maxRpm, QPainter &painter)
{
    int maxIndicator = maxRpm/1000;
    QPoint base;
    base.setX(width()/2);
    base.setY(height() - 14 - 9);
    int const markRadius = 65;

    painter.setPen(QPen(QBrush("black"),1));

    for(int i=0;i<=maxIndicator;i++)
    {
        float drawAngleDegrees = 180.0 * (float)i/maxIndicator;
        int x = base.x() - qCos(qDegreesToRadians(drawAngleDegrees)) * markRadius;
        int y = base.y() - qSin(qDegreesToRadians(drawAngleDegrees)) * markRadius;
        PixelStr::drawStr(x,y,QString::number(i),18,painter,Qt::AlignHCenter);
    }
}

void PpgDial::drawFuelLevel(float levelPercentage, QPainter &painter)
{
    const int width = 5;
    int height = 55 * levelPercentage/100.0;
    const int x = 189;
    const int y = 6 + (55-height);
    painter.fillRect(x,y,width,height,Qt::black);
}

PpgDial::PpgDial(UiElementDescriptor uiDescriptor, QWidget *parent) : BasicUiElement(parent)
{
    mUiElementDescriptor = uiDescriptor;
    move(mUiElementDescriptor.possition);
    resize(uiDescriptor.with,mUiElementDescriptor.height);

    connect(&PpgManager::instance().ppg,&Ppg::rpmAverageChanged,
            this,&PpgDial::setRpm);
}

void PpgDial::resizeEvent(QResizeEvent *event)
{
    Q_UNUSED ( event )
}

void PpgDial::paintEvent(QPaintEvent *event)
{
    Q_UNUSED ( event )
    QPainter painter(this);

    painter.setPen(QPen(QBrush("black"),1));

    QPixmap image("resources/bmp/ppg-gauge.bmp");
    painter.drawPixmap(QPoint(0,0),image);

    int maxRpm = PpgManager::instance().maxRpm();

    float drawAngleDegrees = (float)mRpm/maxRpm * 180;
    QPoint base;
    base.setX(width()/2);
    base.setY(height() - 14);
    int const indicatorLength = 50;

    painter.setPen(QPen(QBrush("black"),5));

    int x = base.x() - qCos(qDegreesToRadians(drawAngleDegrees)) * indicatorLength;
    int y = base.y() - qSin(qDegreesToRadians(drawAngleDegrees)) * indicatorLength;

    painter.drawLine(base.x(),base.y(),x,y);

    drawRpmMarks(maxRpm,painter);

    const int archRadius = 80;
    QRect archRectangle(base.x()-archRadius,base.y()-archRadius,2*archRadius,2*archRadius);
    painter.setPen(QPen(QBrush("black"),2));
    painter.drawArc(archRectangle,0,180*16);

    float fuelPercentage = PpgManager::instance().ppg.fuelLevelLiters()/PpgManager::instance().fuelTotal()*100;
    if(fuelPercentage<0)fuelPercentage = 0;
    drawFuelLevel(fuelPercentage,painter);

    QString consumptionStr = QString::number(PpgManager::instance().ppg.fuelConsumptionLitersPerHour(),'f',1)+" l/h";

    painter.setPen(QPen(QBrush("black"),1));

    painter.fillRect(65,65,70,15,Qt::white);
    painter.drawRect(65,65,70,15);

    PixelStr::drawStr(100,65,consumptionStr,18,painter,Qt::AlignHCenter);
}

void PpgDial::setRpm(int rpm)
{
    mRpm = rpm;
    update();
}

void PpgDial::setConsumption(int consumption)
{
    mConsumption = consumption;
}
