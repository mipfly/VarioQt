/*
VarioQt
Copyright (C) 2019  SC TechSwarm SRL

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

#include "FlightPlotUi.h"

#include <QWidget>
#include <QPainter>
#include <QTime>
#include <QDebug>

#include <math.h>

#include "IGC/IgcParser.h"
#include "Ui/Utils/PixelStr.h"

FlightPlotUI::FlightPlotUI(QWidget *parent):QWidget(parent)
{
}

void FlightPlotUI::zoomIn()
{
    mActionBtn = "Key: In";
    if(mMetersToPixels<0.1)
    {
        mMetersToPixels += 0.01;
    }
    else
        if(mMetersToPixels<0.65)
            mMetersToPixels += 0.05;
    qDebug()<<mMetersToPixels;
}

void FlightPlotUI::zoomOut()
{
    mActionBtn = "Key: Out";
    if(mMetersToPixels > 0.1)
        mMetersToPixels -= 0.05;
    else
    {
        if(mMetersToPixels > 0.02)
        {
            mMetersToPixels -= 0.01;
        }
    }
    qDebug()<<mMetersToPixels;
}

void FlightPlotUI::panLeft()
{
    mActionBtn = "Key: Left";
    if (mXOffset > -230)
        mXOffset -= 10;
}

void FlightPlotUI::panRight()
{
    mActionBtn = "Key: Right";
    if (mXOffset < 230)
        mXOffset += 10;
}

void FlightPlotUI::panUp()
{
    mActionBtn = "Key: Up";
    if (mYOffset > -150)
        mYOffset -= 10;
}

void FlightPlotUI::panDown()
{
    mActionBtn = "Key: Down";
    if (mYOffset < 150)
        mYOffset += 10;
}

void FlightPlotUI::gpioPressed(int btn)
{
    qDebug()<<"pressed "<<btn;
    if(btn == 3)
    {
        //reset caption key
        mActionBtn = "";

        mAaction = FlightPlotUIActions(mAaction+1);

        if(mAaction >= FlightPlotUIActions::Size)
        {
            //restart FlightPlotUIActions mode
            mAaction = FlightPlotUIActions::Zoom;
        }

    }
    if(btn == 1)
    {
        switch (mAaction)
        {
        case FlightPlotUIActions::Zoom:
        {
            zoomIn();
            break;
        }
        case FlightPlotUIActions::PanUpDown:
        {
            panUp();
            break;
        }
        case FlightPlotUIActions::PanRightLeft:
        {
            panLeft();
            break;
        }
        default:
            break;
        }
    }

    if(btn == 2)
    {
        switch (mAaction)
        {
        case FlightPlotUIActions::Zoom:
        {
            zoomOut();
            break;
        }
        case FlightPlotUIActions::PanUpDown:
        {
            panDown();
            break;
        }
        case FlightPlotUIActions::PanRightLeft:
        {
            panRight();
            break;
        }
        default:
            break;
        }
    }
    repaint();
}

void FlightPlotUI::gpioLongPressed(int btn)
{
    Q_UNUSED ( btn )
}

void FlightPlotUI::setIGCPath(QString path)
{
    mIgcPath = path;
    mIgcParser.setPath(path);
    mIgcParser.parse();
}

void FlightPlotUI::paintEvent(QPaintEvent *event)
{
    Q_UNUSED ( event )
    QPainter painter(this);

    painter.fillRect(0, 0, width(), height(), Qt::white);

    qDebug()<<"startIGCProcess";

    Coord center;
    center.setLat( (mIgcParser.latMax() + mIgcParser.latMin())/2 );
    center.setLon( (mIgcParser.lonMax() + mIgcParser.lonMin())/2 );


    if(mIgcParser.igcLogEntrys.count()<2)return;

    double distanceM = center.distanceSphere(mIgcParser.igcLogEntrys[0].coordonates).toMeters();
    double aob = center.bearingTo(mIgcParser.igcLogEntrys[0].coordonates);
    QPoint pPoint;
    pPoint.setX((width()+mXOffset)/2+distanceM*mMetersToPixels*sin(aob));
    pPoint.setY((height()+mYOffset)/2-distanceM*mMetersToPixels*cos(aob));

    foreach(igcLogEntry ile,mIgcParser.igcLogEntrys)
    {
        QPoint aPoint;
        distanceM = center.distanceSphere(ile.coordonates).toMeters();
        aob = center.bearingTo(ile.coordonates);
        aPoint.setX((width()+mXOffset)/2+distanceM*mMetersToPixels*sin(aob));
        aPoint.setY((height()+mYOffset)/2-distanceM*mMetersToPixels*cos(aob));
        painter.drawLine(pPoint,aPoint);
        pPoint.setX(aPoint.x());
        pPoint.setY(aPoint.y());
    }



    painter.fillRect(0,0,width(),25,Qt::black);
    painter.setPen(QPen(QColor("white")));

    painter.fillRect(0,height()-25,width(),25,Qt::black);


    if(10000*mMetersToPixels <=150)
    {
        PixelStr::drawStr(4, 6, "10 km", 14, painter);
        painter.fillRect(50,6,10000*mMetersToPixels,14,Qt::white);
    } else if(5000*mMetersToPixels <=150)
    {
        PixelStr::drawStr(4, 6, "5 km", 14, painter);
        painter.fillRect(50,6,5000*mMetersToPixels,14,Qt::white);
    } else if(2000*mMetersToPixels <=150)
    {
        PixelStr::drawStr(4, 6, "2 km", 14, painter);
        painter.fillRect(50,6,2000*mMetersToPixels,14,Qt::white);
    } else if(1000 *mMetersToPixels <=150)
    {
        PixelStr::drawStr(4, 6, "1 km", 14, painter);
        painter.fillRect(50,6,1000*mMetersToPixels,14,Qt::white);
    } else if(500 *mMetersToPixels <=150)
    {
        PixelStr::drawStr(4, 6, "500 m", 14, painter);
        painter.fillRect(50,6,500*mMetersToPixels,14,Qt::white);
    } else if(200 *mMetersToPixels <=150)
    {
        PixelStr::drawStr(4, 6, "200 m", 14, painter);
        painter.fillRect(50,6,200*mMetersToPixels,14,Qt::white);
    }

    switch (mAaction)
    {
    case FlightPlotUIActions::Zoom:
    {
        PixelStr::drawStr(4, 182, "Mode: Zoom_In_Out. " + mActionBtn, 14, painter);
        break;
    }
    case FlightPlotUIActions::PanUpDown:
    {
        PixelStr::drawStr(4, 182, "Mode: Up_Down. " + mActionBtn, 14, painter);
        break;
    }
    case FlightPlotUIActions::PanRightLeft:
    {
        PixelStr::drawStr(4, 182, "Mode: Right_Left. " + mActionBtn, 14, painter);
        break;
    }
    default:
        break;
    }

    qDebug()<<"endIGCProcess";

}
