#include "TermalCentering.h"

#include <QPainter>
#include <QDebug>
#include <QtMath>

#include "Application/ApplicationManager.h"
#include "Avionics/AircraftManager.h"
#include "Avionics/WindManager.h"
#include "Ui/Utils/PixelStr.h"

namespace
{
double amap(double x, double in_min, double in_max, double out_min, double out_max)
{
    return (x - in_min) * (out_max - out_min) / (in_max - in_min) + out_min;
}
#define constrain(amt,low,high) ((amt)<(low)?(low):((amt)>(high)?(high):(amt)))
}

double TermalCentering::mMetersToPixels = 0.5;

TermalCentering::TermalCentering(UiElementDescriptor uiDescriptor, QWidget *parent) : BasicUiElement(parent)
{
    connect(&FlightDataRouter::instance(), &FlightDataRouter::sourceStateInvalidated,
            this, [this](quint64) { mWindFx = mWindFy = 0; mWindInit = false; update(); }, Qt::DirectConnection);
    mUiElementDescriptor = uiDescriptor;
    move(mUiElementDescriptor.possition);
    resize(uiDescriptor.with,mUiElementDescriptor.height);

    connect(&AircraftManager::instance().aircraft,&Aircraft::courseChanged,this,&TermalCentering::pushCourse);

    pushCourse(AircraftManager::instance().aircraft.course());

    mWindSockImg.load("resources/bmp/windsock.bmp");

    update();
}

void TermalCentering::paintEvent(QPaintEvent *event)
{
    const Aircraft &sourceAircraft = AircraftManager::instance().aircraft;
    if (!sourceAircraft.legacyFlightOutputsAllowed()) {
        QPainter unavailable(this); unavailable.drawText(rect(), Qt::AlignCenter, "--"); return;
    }
    if (sourceAircraft.sourceStateWasReset() &&
        (!sourceAircraft.available(FlightDataRouter::Field::Course) || !sourceAircraft.available(FlightDataRouter::Field::Coordinate)
         || !sourceAircraft.available(FlightDataRouter::Field::VerticalSpeed) || !WindManager::instance().available())) {
        QPainter unavailable(this); unavailable.drawText(rect(), Qt::AlignCenter, "--"); return;
    }
    Q_UNUSED ( event )
    QPainter painter(this);

    painter.setPen(QColor(Qt::black));
    //painter.fillRect(0, 0, width(), height(), Qt::white);

    if (ApplicationManager::instance().termalCenteringUiSettings.apperance() == 0) {

        painter.drawRect(0, 0, width(), height());

        painter.drawLine(width()/2,0,width()/2,height());
        painter.drawLine(0,height()/2,width(),height()/2);
    }

    painter.drawEllipse(QPoint(static_cast<int>(width()/2),static_cast<int>(height()/2)),static_cast<int>(mMetersToPixels*100),static_cast<int>(mMetersToPixels*100));

    //draw wind start
    if(mUiElementDescriptor.unit=="mi/h")
    {
        PixelStr::drawStr(45,1,QString::number(WindManager::instance().windSpeed().toMilesPerHour(),'f',0),22,painter);
        PixelStr::drawStr(2,21,"mi/h",14,painter);
    }
    else
    {
        PixelStr::drawStr(45,1,QString::number(WindManager::instance().windSpeed().toKilometersPerHour(),'f',0),22,painter);
        PixelStr::drawStr(2,21,"km/h",14,painter);
    }

    painter.drawPixmap(QPoint(1,1),mWindSockImg);

    QPainter painter2(this);
    int _xc = 31;
    int _yc = 10;

    int h1 = 6, h2 = 2, h3 = 6, wd = 5;
    //int h1 = 5, h2 = 3, h3 = 5, wd = 3;
    QPoint arrPts[] { {_xc, _yc-h1}, {_xc-wd, _yc+h3}, {_xc, _yc+h2}, {_xc+wd, _yc+h3} };

    float angleRad = WindManager::instance().windDir().value()-AircraftManager::instance().aircraft.course().value()+M_PI;

    for  (QPoint &pt : arrPts) {
        qreal oldX = qreal(pt.x() - _xc);
        qreal oldY = qreal(pt.y() - _yc);

        int x = -int(oldX * qCos(angleRad) + oldY * qSin(angleRad));
        int y = int(oldY * qCos(angleRad) - oldX * qSin(angleRad));

        pt.setX(x + _xc);
        pt.setY(y + _yc);
    }
    painter2.setBrush(Qt::white);
    painter2.drawEllipse(QPoint(31,10),9,9);


    painter2.setPen(QPen(QBrush("black"),2));
    painter2.drawPolygon(arrPts, 4);
    painter2.setBrush(Qt::black);
    //draw wind end

    int i;
    Speed vSpeedMax = -1; //negative speeds are not taken into account

    const QList<FlightTrailPoint> &trail = AircraftManager::instance().flightTrail.trail();

    int startPoint = trail.count()-ApplicationManager::instance().termalCenteringUiSettings.pathLengthSeconds()*5;
    if(startPoint<0)startPoint = 0;

    for(i=startPoint;i<trail.count();i++)
    {
        if(trail.at(i).verticalSpeed>vSpeedMax)
        {
            vSpeedMax = trail.at(i).verticalSpeed;
        }
    }


    double vspeedScaleCMPS = 0.1;
    vspeedScaleCMPS = amap((double)vSpeedMax.value()*100,100,500,0.1,0.03);
    vspeedScaleCMPS = constrain(vspeedScaleCMPS,0.03,0.1);
    vspeedScaleCMPS /= 2.5;

    // Vario scale at right side of widget.

    int vSpeedCMPS = AircraftManager::instance().aircraft.verticalSpeed().value()*100;

    if (ApplicationManager::instance().termalCenteringUiSettings.apperance() == 0) {

        painter.drawLine(width()-12,height()/2,width(),height()/2);

        for(int i=-5;i<=5;i++)
        {
            painter.drawLine(width()-10,height()/2 - i*10,width(),height()/2 - i*10);
        }

        painter.setBrush(QBrush(Qt::black));
        if(vSpeedCMPS>0)painter.drawRect(width()-7,height()/2,10,-vSpeedCMPS/10);
        else painter.drawRect(width()-7,height()/2,10,-vSpeedCMPS/10);
    }

    double distanceMax = 0;
    int drawPostscale = ApplicationManager::instance().termalCenteringUiSettings.pointDrawPostscale();
    int drawStep = 0;
    if(startPoint == 0)mDrawPostscaleOffset = 0;
    int pathMarkerSize = ApplicationManager::instance().termalCenteringUiSettings.pathMarkerSize();
    // Optionally advect each point downwind by its own age (trail is ~5 Hz) so a
    // wind-drifting thermal is shown in the air-mass frame — steady around you
    // instead of a drifting spiral. Toggled from Algorithms / Thermaling.
    const bool windComp = ApplicationManager::instance().termalCenteringUiSettings.windCompensation();

    // Ease the wind used for advection toward the latest estimate (as a vector,
    // so speed and direction change together) instead of snapping the path.
    {
        const double ws = WindManager::instance().windSpeed().value();
        const double fb = WindManager::instance().windDir().toRadians() + M_PI;
        const double fx = ws * cos(fb), fy = ws * sin(fb);
        if(!mWindInit) { mWindFx = fx; mWindFy = fy; mWindInit = true; }
        else { const double a = 0.12; mWindFx += a*(fx-mWindFx); mWindFy += a*(fy-mWindFy); }
    }
    const double driftSpeed  = sqrt(mWindFx*mWindFx + mWindFy*mWindFy);
    const double flowBearing = atan2(mWindFy, mWindFx);

    for(i=startPoint;i<trail.count();i++)
    {
        Coord pt = trail.at(i).possition;
        if(windComp && driftSpeed > 0.0)
            pt.translateTo(driftSpeed * (trail.count()-1 - i) / 5.0, flowBearing);

        if(trail.at(i).verticalSpeed>=0.1)
        {
            if((drawStep++ + mDrawPostscaleOffset)%drawPostscale!=0)continue;
            //determine the distance and heading from center to point
            double distance = trail.last().possition.distanceSphere(pt).toMeters();
            double aob = trail.last().possition.bearingTo(pt);
            aob -= mCourse.toRadians();
            distance *= mMetersToPixels;
            if(distance>distanceMax && (trail.count()-i)<(30*5))distanceMax = distance;
            painter.setBrush(Qt::black);
            painter.drawEllipse(QPoint(width()/2 + sin(aob)*distance,
                                       height()/2 - cos(aob)*distance),
                                (int)(trail.at(i).verticalSpeed.value()* 100 * vspeedScaleCMPS + 1),
                                (int)(trail.at(i).verticalSpeed.value()* 100 * vspeedScaleCMPS + 1));
        }
        else
        {
            //determine the distance and heading from center to point
            double distance = trail.last().possition.distanceSphere(pt).toMeters();
            double aob = trail.last().possition.bearingTo(pt);
            aob -= mCourse.toRadians();
            distance *= mMetersToPixels;
            painter.setBrush(Qt::black);

            if (pathMarkerSize == 1) {
                painter.drawPoint(width()/2 + sin(aob)*distance,
                                  height()/2 - cos(aob)*distance);
            } else {
                painter.drawRect(width()/2 + sin(aob)*distance, height()/2 - cos(aob)*distance, pathMarkerSize, pathMarkerSize);
            }
        }
    }

    if(distanceMax>height()/2-10)
    {
        //decrease draw size by decreaseing metersToPixels
        mMetersToPixels-=0.005;
        if(mMetersToPixels<0.2)mMetersToPixels=0.2;
    }
    if(distanceMax<height()/2-15)
    {
        //increase draw size by increaseing metersToPixels
        mMetersToPixels+=0.005;
        if(mMetersToPixels>1)mMetersToPixels=1;
    }
}

void TermalCentering::pushCourse(Angle course)
{
    mCourse = course;
    mDrawPostscaleOffset ++;
    if(mDrawPostscaleOffset >= ApplicationManager::instance().termalCenteringUiSettings.pointDrawPostscale())
        mDrawPostscaleOffset = 0;
    update();
}
