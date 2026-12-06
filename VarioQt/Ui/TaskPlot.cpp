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

#include "Ui/Utils/ButtonHints.h"
#include "Ui/Utils/BoxColourScheme.h"
#include "TaskPlot.h"
#include <QPainter>
#include <QDebug>
#include <QtMath>

#include "NavigationWaypoint/TaskManager.h"
#include "Avionics/AircraftManager.h"
#include "MapScaleIndicator.h"
#include "NavigationUtils/Coord.h"
#include "Utils/PixelStr.h"
#include "UnitsUtils/UnitManager.h"

double TaskPlot::_metersToPixels = 0.05;

TaskPlot::TaskPlot(UiElementDescriptor uiDescriptor, QWidget *parent) : BasicUiElement(parent)
{
    setObjectName("TaskPlot");
    mUiElementDescriptor = uiDescriptor;
    move(mUiElementDescriptor.possition);
    resize(uiDescriptor.with,mUiElementDescriptor.height);
    pTask = &TaskManager::instance().task;
    pFac = &TaskManager::instance().faiAssistCompute;
    invalidateTimer.setInterval(200);
    connect(&invalidateTimer,SIGNAL(timeout()),this,SLOT(invalidateTimerTick()));
    invalidateTimer.start();
}

void TaskPlot::invalidateTimerTick()
{
    update();
}

void TaskPlot::setShowTaskData(bool value)
{
    showTaskData = value;
}

void TaskPlot::setPTask(Task *value)
{
    pTask = value;
}

void TaskPlot::zoomIn()
{
    _metersToPixels *= 1.2;
}

void TaskPlot::zoomOut()
{
    _metersToPixels *= 0.8;
}

void TaskPlot::focus()
{
    gotFocus = true;
    update();
}

void TaskPlot::unfocus()
{
    gotFocus = false;
    update();
}

/* Button 2 steps in, button 3 steps out -- DynamicUi hands them over as 1 and 2
   once button 4 has turned zoom mode on. */
void TaskPlot::shortPress(int btn)
{
    if (!gotFocus)
        return;

    if (btn == 1) zoomIn();
    if (btn == 2) zoomOut();

    update();
}

void TaskPlot::zoomToExtent()
{
    _zoomExtentEnabled = !_zoomExtentEnabled;
}

void TaskPlot::paintEvent(QPaintEvent *event)
{
    Q_UNUSED ( event )
    if(pTask == nullptr)return;
    QPainter painter(this);
    if (!AircraftManager::instance().aircraft.legacyFlightOutputsAllowed()) {
        painter.drawText(rect(), Qt::AlignCenter, "--"); return;
    }
    Coord center;
    // Until take-off is detected, put the instrument on the optimised start
    // point: the plot then shows the task as it will be flown, from the exit
    // point the route actually uses, instead of the walk from the car park.
    if(pTask->getCenterOnStart() == true && pTask->getFlying() == false)
        center = pTask->getStartPoint();
    if(!center.isValid())
        center = pTask->getCenter();


    if ((pTask->getNavToSpecial() == true)&&(_zoomExtentEnabled == true)) {
        _metersToPixels = (110/(pTask->getDistWp()*1000));

        if (_metersToPixels > 0.4) _metersToPixels = 0.4;

        painter.fillRect(width()-30,10,30,10,QBrush("black"));
        painter.setPen(QColor("white"));
        painter.drawText(width()-28,18,"Auto");
    }

    const QColor waypointCol = BoxColours::resolveIndicatorColor(
        mUiElementDescriptor.waypointColor, mUiElementDescriptor.colourPanel, mUiElementDescriptor.colorMode);
    const QColor trailCol = BoxColours::resolveIndicatorColor(
        mUiElementDescriptor.trailColor, mUiElementDescriptor.colourPanel, mUiElementDescriptor.colorMode);

    painter.setPen(QPen(trailCol));

    double metersToPixels = _metersToPixels;

    if(pTask->zoom())metersToPixels = 0.5;

    int tpId=0;

    QVector<QPointF> centers;
    QPolygonF poly;
    poly.clear();
    foreach (Coord coord, pFac->getTaskPoints()) {
        double distanceMeters = center.distanceAuto(coord).toMeters();

        double angleToCenter = center.bearingTo(coord);

        double distancePixels = distanceMeters * metersToPixels;
        //qDebug()<<distancePixels;
        QPointF center(distancePixels*sin(angleToCenter),distancePixels*cos(angleToCenter)*-1);
        poly.append(QPointF(center.x()+width()/2,center.y()+height()/2));
        //painter.drawPoint(center.x()+width()/2,center.y()+height()/2);
    }
    painter.drawPolyline(poly);

    foreach (TurnPoint tp, pTask->getTurnPoints()) {
        double distanceMeters = center.distanceAuto(tp.getWaypoint().coordonate()).toMeters();

        double angleToCenter = center.bearingTo(tp.getWaypoint().coordonate());

        double distancePixels = distanceMeters * metersToPixels;
        //qDebug()<<distancePixels;
        QPointF center(distancePixels*sin(angleToCenter),distancePixels*cos(angleToCenter)*-1);
        centers.append(center);

        QPen pen;
        if(pTask->getNavTargetIndex() == tpId) {
            pen.setColor(waypointCol);
            pen.setStyle(Qt::PenStyle::SolidLine);
        } else {
            pen.setColor(Qt::black);
            pen.setStyle(Qt::PenStyle::DotLine);
        }
        painter.setPen(pen);

        if(tp.getGoal() != TurnPoint::GoalType::Line)
        {
            painter.drawEllipse(center.x() + width()/2 - tp.getRadiusLengthMeters() * metersToPixels,
                                center.y() + height()/2 - tp.getRadiusLengthMeters() * metersToPixels,
                                tp.getRadiusLengthMeters() * metersToPixels * 2,
                                tp.getRadiusLengthMeters() * metersToPixels * 2);
        }
        else
        {
            double goalLinePerpendicular = pTask->getGoalLineAngle(tpId);

            QPointF lineCenterWidget(center.x()+width()/2,center.y()+height()/2);
            double lineLength = tp.getRadiusLengthMeters() / 2 * metersToPixels;
            double lineOffsetX = lineLength * sin(goalLinePerpendicular+M_PI_2);
            double lineOffsetY = lineLength * cos(goalLinePerpendicular+M_PI_2);
            painter.drawLine(lineCenterWidget.x(),
                             lineCenterWidget.y(),
                             lineCenterWidget.x()+lineOffsetX,
                             lineCenterWidget.y()-lineOffsetY);

            painter.drawLine(lineCenterWidget.x(),
                             lineCenterWidget.y(),
                             lineCenterWidget.x()-lineOffsetX,
                             lineCenterWidget.y()+lineOffsetY);

        }
        tpId++;
    }

    int navTarget = pTask->getNavTargetIndex();

    if((navTarget<centers.count() && navTarget >=0) || pTask->getNavToSpecial()==true)
    {
        QPen pen;
        pen.setColor(waypointCol);
        pen.setStyle(Qt::PenStyle::DashLine);
        painter.setPen(pen);

        Coord targetWpOptimum = pTask->getNextNavTarget();

        double distanceMeters = center.distanceAuto(targetWpOptimum).toMeters();

        double angleToCenter = center.bearingTo(targetWpOptimum);

        double distancePixels = distanceMeters * metersToPixels;
        //qDebug()<<distancePixels;
        QPointF targetWpOptimumXY(distancePixels*sin(angleToCenter),distancePixels*cos(angleToCenter)*-1);

        painter.drawLine(targetWpOptimumXY.x()+width()/2,
                         targetWpOptimumXY.y()+height()/2,
                         width()/2,
                         height()/2
                         );

        pen.setWidth(2);
        painter.save();
        painter.setPen(pen);
        painter.drawRect((targetWpOptimumXY.x()+width()/2)-2, (targetWpOptimumXY.y()+height()/2)-2, 4,4);
        painter.restore();

        if(pTask->getNavToSpecial()==false)
        {
            QPen legPen(Qt::black);
            legPen.setStyle(Qt::PenStyle::DashLine);
            painter.setPen(legPen);
            for(int i=navTarget+1;i<centers.count();i++)
            {
                Coord targetWpOptimumNext = pTask->getOptimisedLocation(i);
                double distanceMeters = center.distanceAuto(targetWpOptimumNext).toMeters();

                double angleToCenter = center.bearingTo(targetWpOptimumNext);

                double distancePixels = distanceMeters * metersToPixels;
                //qDebug()<<distancePixels;
                QPointF targetWpOptimumXYNext(distancePixels*sin(angleToCenter),distancePixels*cos(angleToCenter)*-1);
                painter.drawLine(targetWpOptimumXY.x()+width()/2,
                                 targetWpOptimumXY.y()+height()/2,
                                 targetWpOptimumXYNext.x()+width()/2,
                                 targetWpOptimumXYNext.y()+height()/2
                                 );
                targetWpOptimumXY = targetWpOptimumXYNext;
            }
        }
    }

    QPainter painter2(this);
    int _xc = width() / 2;
    int _yc = height() / 2;

    double lineOffsetX = 600 * sin(pTask->getCourse().value());
    double lineOffsetY = 600 * cos(pTask->getCourse().value());


    painter2.drawLine(width()/2,
                      height()/2,
                      width()/2+lineOffsetX,
                      height()/2-lineOffsetY
                      );

    int h1 = 6, h2 = 2, h3 = 6, wd = 5;
    //int h1 = 5, h2 = 3, h3 = 5, wd = 3;
    QPoint arrPts[] { {_xc, _yc-h1}, {_xc-wd, _yc+h3}, {_xc, _yc+h2}, {_xc+wd, _yc+h3} };

    float angle =  pTask->getCourse().toRadians();

    for  (QPoint &pt : arrPts) {
        qreal oldX = qreal(pt.x() - _xc);
        qreal oldY = qreal(pt.y() - _yc);

        int x = int(oldX * qCos(angle) - oldY * qSin(angle));
        int y = int(oldY * qCos(angle) + oldX * qSin(angle));

        pt.setX(x + _xc);
        pt.setY(y + _yc);
    }
    painter2.setBrush(Qt::white);
    painter2.drawEllipse(QPoint(width()/2,height()/2),9,9);


    painter2.setPen(QPen(QBrush("black"),2));
    painter2.drawPolygon(arrPts, 4);

    if(showTaskData)
    {
        QString OptimisedLength = tr("Total op: ");
        SystemDistance totalLength(pTask->getOptimisedTaskLength()*1000);
        OptimisedLength += QString::number(totalLength.getValuePrefferedFormat(),'f',2) + " " + totalLength.getPrefferedFormat();
        //painter.setPen(Qt::black);
        painter2.setPen(QPen(QBrush("black"),1));
        PixelStr::drawStr(0,0,OptimisedLength,14,painter2);
    }

    MapScaleIndicator mapScale(this);
    mapScale.setMetersToPixels(metersToPixels);
    mapScale.setTargetWidth(50);
    mapScale.paint(5,height()-14);

    // In zoom mode the two buttons that change the scale label themselves.
    if (gotFocus)
        ButtonHints::drawZoomHints(this, painter2);
}

void TaskPlot::hide()
{
    QWidget::hide();
    showTaskData = false;
}

QString TaskPlot::getUnit() const
{
    return unit;
}

void TaskPlot::setUnit(const QString &value)
{
    unit = value;
}
