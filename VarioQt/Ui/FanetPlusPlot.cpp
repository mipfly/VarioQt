#include "FanetPlusPlot.h"
#include <QPainter>
#include <QtMath>

#include "Ui/Utils/PixelStr.h"
#include "Ui/Utils/BoxColourScheme.h"
#include "Ui/Utils/DisplayColors.h"
#include "Ui/MapScaleIndicator.h"

#include "Avionics/AircraftManager.h"
#include "DataSources/FanetPlusManager.h"

float FanetPlusPlot::_metersToPixels = 0.2;

FanetPlusPlot::FanetPlusPlot(UiElementDescriptor uiDescriptor, QWidget *parent):BasicUiElement(parent)
{
    mUiElementDescriptor = uiDescriptor;
    move(mUiElementDescriptor.possition);
    resize(uiDescriptor.with,mUiElementDescriptor.height);

    connect(&mUpdateTimer,&QTimer::timeout,this,&FanetPlusPlot::updateTimerTick);
    mUpdateTimer.start(200);
}

void FanetPlusPlot::paintEvent(QPaintEvent *event)
{
    Q_UNUSED ( event )
    QPainter painter(this);
    if (!AircraftManager::instance().aircraft.legacyFlightOutputsAllowed()) {
        painter.drawText(rect(), Qt::AlignCenter, "--"); return;
    }
    QPoint center(width()/2,height()/2);
    const QColor gliderCol = BoxColours::resolveIndicatorColor(
        mUiElementDescriptor.gliderColor, mUiElementDescriptor.colourPanel, mUiElementDescriptor.colorMode);
    const QColor trafficAboveCol = BoxColours::resolveIndicatorColor(
        mUiElementDescriptor.trafficAboveColor, mUiElementDescriptor.colourPanel, mUiElementDescriptor.colorMode, true);
    painter.setBrush(gliderCol);
    painter.drawEllipse(center,4,4);

    Coord myCoord = AircraftManager::instance().aircraft.coord();
    // Track-up while moving; north-up when (nearly) still, where the GPS
    // course is only noise and would spin the picture (e.g. a ground test).
    const bool moving = AircraftManager::instance().aircraft.speed().toKilometersPerHour() > 5;
    Angle myCourse = moving ? AircraftManager::instance().aircraft.course() : Angle::fromDegrees(0);
    int myHeightMeters = AircraftManager::instance().aircraft.mslHeight().toMeters();

    double distanceMax = 0;

    foreach (FanetPlusCraft trackedCraft, FanetPlusManager::instance().trackedCrafts()) {
        if(trackedCraft.lastInfo().secsTo(QTime::currentTime()) > 30)continue;
        double distance = myCoord.distanceSphere(trackedCraft.coord()).toMeters();
        double aob = myCoord.bearingTo(trackedCraft.coord());
        aob -= myCourse.toRadians();
        distance *= _metersToPixels;
        if(distance>distanceMax)distanceMax = distance;
        drawCraft(painter,
                  QPoint(width()/2 + sin(aob)*distance,
                         height()/2 - cos(aob)*distance),
                  trackedCraft.course(),
                  trackedCraft.mslHeight(),
                  trackedCraft.verticalSpeed(),
                  trackedCraft.mslHeight().toMeters() > myHeightMeters
                      ? trafficAboveCol
                      : QColor(Qt::white), // M7D (BRW): traffic above is red on RBW
                  // A pilot on the ground asking for help matters more than
                  // the name.
                  trackedCraft.needsHelp() ? QString("HELP") : trackedCraft.name().left(8)
                  );
    }

    //drawCraft(painter, center-QPoint(20,20),Angle::fromDegrees(90),Height(1500),Speed(-1.5), Qt::white);
    //drawCraft(painter, center-QPoint(-20,-20),Angle::fromDegrees(0),Height(500),Speed(-1.2), Qt::black);

    QPen pen;
    pen.setStyle(Qt::DashLine);
    painter.setPen(pen);
    painter.setBrush(Qt::transparent);
    painter.drawEllipse(static_cast<QPointF>(center),500.0*_metersToPixels,500.0*_metersToPixels);


    MapScaleIndicator mapScale(this);
    mapScale.setMetersToPixels(_metersToPixels);
    mapScale.setTargetWidth(50);
    mapScale.paint(5,height()-14);

    //_metersToPixels = 2.5;


    if(distanceMax>height()/2-10)
    {
        //decrease draw size by decreaseing metersToPixels
        // Proportional steps, so it zooms out to tens of km in a few frames.
        _metersToPixels*=0.95;
        if(_metersToPixels<0.003)_metersToPixels=0.003;
    }
    if(distanceMax<height()/2-15)
    {
        //increase draw size by increaseing metersToPixels
        _metersToPixels*=1.03;
        if(_metersToPixels>0.2)_metersToPixels=0.2;
    }
}

void FanetPlusPlot::drawCraft(QPainter &painter, QPoint cartezian, Angle heading, Height height, Speed vSpeed, QColor fillColor, const QString &label)
{
    if(!label.isEmpty())
        PixelStr::drawStr(cartezian.x()+14,cartezian.y()-37,label,14,painter);

    painter.setPen(QPen(QBrush(Qt::black),1));
    painter.drawLine(cartezian,cartezian-QPoint(-14,14));
    painter.drawLine(cartezian-QPoint(-14,14),cartezian-QPoint(-34,14));

    PixelStr::drawStr(cartezian.x()+14,cartezian.y()-26,QString::number(height.toMeters()),14,painter);
    PixelStr::drawStr(cartezian.x()+14,cartezian.y()-15,QString::number(vSpeed.value(),'f',1),14,painter);

    int h1 = 6, h2 = 2, h3 = 6, wd = 5;

    int _xc = cartezian.x();
    int _yc = cartezian.y();

    QPoint arrPts[] { {_xc, _yc-h1}, {_xc-wd, _yc+h3}, {_xc, _yc+h2}, {_xc+wd, _yc+h3} };

    float angle =  heading.toRadians();

    for  (QPoint &pt : arrPts) {
        qreal oldX = qreal(pt.x() - _xc);
        qreal oldY = qreal(pt.y() - _yc);

        int x = int(oldX * qCos(angle) - oldY * qSin(angle));
        int y = int(oldY * qCos(angle) + oldX * qSin(angle));

        pt.setX(x + _xc);
        pt.setY(y + _yc);
    }

    painter.setBrush(fillColor);
    painter.setPen(QPen(QBrush("black"),2));
    painter.drawPolygon(arrPts, 4);
}

void FanetPlusPlot::updateTimerTick()
{
    update();
}

