#include "TermalCentering.h"

#include <QPainter>
#include <QDebug>
#include <QtMath>

#include "Application/ApplicationManager.h"
#include "Avionics/AircraftManager.h"

namespace
{
double amap(double x, double in_min, double in_max, double out_min, double out_max)
{
    return (x - in_min) * (out_max - out_min) / (in_max - in_min) + out_min;
}
#define constrain(amt,low,high) ((amt)<(low)?(low):((amt)>(high)?(high):(amt)))
}

TermalCentering::TermalCentering(UiElementDescriptor uiDescriptor, QWidget *parent) : BasicUiElement(parent)
{
    mUiElementDescriptor = uiDescriptor;
    move(mUiElementDescriptor.possition);
    resize(uiDescriptor.with,mUiElementDescriptor.height);
    mMetersToPixels = 0.5;

    connect(&AircraftManager::instance().aircraft,&Aircraft::courseChanged,this,&TermalCentering::pushCourse);

    mWindSockImg.load("resources/bmp/windsock.bmp");

    update();
}

void TermalCentering::paintEvent(QPaintEvent *event)
{
    Q_UNUSED ( event )
    QPainter painter(this);

    painter.setPen(QColor(Qt::black));
    //painter.fillRect(0, 0, width(), height(), Qt::white);

    if (ApplicationManager::instance().termalCenteringUiSettings.apperance() == 0) {

        painter.drawRect(0, 0, width(), height());

        painter.drawLine(width()/2,0,width()/2,height());
        painter.drawLine(0,height()/2,width(),height()/2);
    }

    painter.drawEllipse(QPoint(width()/2,height()/2),mMetersToPixels*100,mMetersToPixels*100);

    //draw wind start
    //painter.drawPixmap(QPoint(1,1),windSockImg);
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
    for(i=startPoint;i<trail.count();i++)
    {
        if(trail.at(i).verticalSpeed>=0.1)
        {
            if((drawStep++ + mDrawPostscaleOffset)%drawPostscale!=0)continue;
            //determine the distance and heading from center to point
            double distance = trail.last().possition.distanceAuto(trail.at(i).possition).toMeters();
            double aob = trail.last().possition.bearingTo(trail.at(i).possition);
            aob -= mCourse.toRadians();
            distance *= mMetersToPixels;
            if(distance>distanceMax)distanceMax = distance;
            painter.setBrush(Qt::black);
            painter.drawEllipse(QPoint(width()/2 + sin(aob)*distance,
                                       height()/2 - cos(aob)*distance),
                                (int)(trail.at(i).verticalSpeed.value()* 100 * vspeedScaleCMPS + 1),
                                (int)(trail.at(i).verticalSpeed.value()* 100 * vspeedScaleCMPS + 1));
        }
        else
        {
            //determine the distance and heading from center to point
            double distance = trail.last().possition.distanceAuto(trail.at(i).possition).toMeters();
            double aob = trail.last().possition.bearingTo(trail.at(i).possition);
            aob -= mCourse.toRadians();
            distance *= mMetersToPixels;
            if(distance>distanceMax)distanceMax = distance;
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
