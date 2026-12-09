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
#include "Ui/Utils/DisplayColors.h"
#include "TrianglePlot.h"
#include "Application/SimulationPolicy.h"
#include <QPainter>
#include <QDebug>
#include <QtMath>

#include "MapScaleIndicator.h"
#include "Utils/PixelStr.h"
#include "NavigationWaypoint/TaskManager.h"
#include "LK8000OLC/OlcManager.h"
#include "Avionics/AircraftManager.h"

double TrianglePlot::_metersToPixels = 0.05;

TrianglePlot::TrianglePlot(UiElementDescriptor uiDescriptor, QWidget *parent, DemoFlightHistory *history) : BasicUiElement(parent)
{
    mDemoHistory = history ? history : SimulationPolicy::demoHistory();
    if (mDemoHistory) connect(mDemoHistory, &DemoFlightHistory::changed, this, [this] { update(); });
    setObjectName("TrianglePlot");
    mUiElementDescriptor = uiDescriptor;
    move(mUiElementDescriptor.possition);
    resize(uiDescriptor.with,mUiElementDescriptor.height);

    pTask = &TaskManager::instance().task;
    pFac = &TaskManager::instance().faiAssistCompute;
    pOLC = &OlcManager::instance().olc;
    invalidateTimer.setInterval(200);
    connect(&invalidateTimer,SIGNAL(timeout()),this,SLOT(invalidateTimerTick()));
    invalidateTimer.start();
}

void TrianglePlot::invalidateTimerTick()
{
    update();
}

void TrianglePlot::zoomIn()
{
    _metersToPixels *= 1.2;
}

void TrianglePlot::zoomOut()
{
    _metersToPixels *= 0.8;
}

void TrianglePlot::focus()
{
    gotFocus = true;
    update();
}

void TrianglePlot::unfocus()
{
    gotFocus = false;
    update();
}

/* Button 2 steps in, button 3 steps out -- DynamicUi hands them over as 1 and 2
   once button 4 has turned zoom mode on. */
void TrianglePlot::shortPress(int btn)
{
    if (!gotFocus)
        return;

    if (btn == 1) zoomIn();
    if (btn == 2) zoomOut();

    update();
}

void TrianglePlot::zoomToExtent()
{
    if (mDemoHistory && mDemoHistory->demoActive()) return; // no recorded task extent
    if(pFac->getMaxDistToTrianglePoint()!=0)_metersToPixels = min(width()/2,height()/2) / pFac->getMaxDistToTrianglePoint();
}

void TrianglePlot::paintEvent(QPaintEvent *event)
{
    Q_UNUSED ( event )
    if (mDemoHistory && mDemoHistory->demoActive()) { paintDemo(); return; }
    QPainter painter(this);
    if (!AircraftManager::instance().aircraft.legacyFlightOutputsAllowed()) {
        painter.drawText(rect(), Qt::AlignCenter, "--"); return;
    }
    Coord center = pTask->getCenter();

    const QColor triangleCol = BoxColours::resolveIndicatorColor(
        mUiElementDescriptor.triangleColor, mUiElementDescriptor.colourPanel, mUiElementDescriptor.colorMode, true);
    const QColor trailCol = BoxColours::resolveIndicatorColor(
        mUiElementDescriptor.trailColor, mUiElementDescriptor.colourPanel, mUiElementDescriptor.colorMode);

    painter.setPen(QPen(triangleCol));


    double metersToPixels = _metersToPixels;

    //determine best zoom to fit triangles
    //if(pFac->getMaxDistToTrianglePoint()!=0)metersToPixels = min(width()/2,height()/2) / pFac->getMaxDistToTrianglePoint();

    double distanceMeters = center.distanceSphere(pFac->getTp1()).toMeters();

    double angleToCenter = center.bearingTo(pFac->getTp1());

    double distancePixels = distanceMeters * metersToPixels;
    //qDebug()<<distancePixels;
    QPointF centerTp1(distancePixels*sin(angleToCenter),distancePixels*cos(angleToCenter)*-1);

    distanceMeters = center.distanceSphere(pFac->getTp2()).toMeters();

    angleToCenter = center.bearingTo(pFac->getTp2());

    distancePixels = distanceMeters * metersToPixels;
    //qDebug()<<distancePixels;
    QPointF centerTp2(distancePixels*sin(angleToCenter),distancePixels*cos(angleToCenter)*-1);

    painter.drawLine(centerTp1.x()+width()/2,centerTp1.y()+height()/2,centerTp2.x()+width()/2,centerTp2.y()+height()/2);

    QPolygonF poly;
    poly.clear();
    foreach (Coord coord, pFac->getLeftAreaPoints()) {
        double distanceMeters = center.distanceSphere(coord).toMeters();

        double angleToCenter = center.bearingTo(coord);

        double distancePixels = distanceMeters * metersToPixels;
        //qDebug()<<distancePixels;
        QPointF center(distancePixels*sin(angleToCenter),distancePixels*cos(angleToCenter)*-1);
        poly.append(QPointF(center.x()+width()/2,center.y()+height()/2));
        //painter.drawPoint(center.x()+width()/2,center.y()+height()/2);
    }
    painter.drawPolygon(poly);
    poly.clear();
    foreach (Coord coord, pFac->getRightAreaPoints()) {
        double distanceMeters = center.distanceSphere(coord).toMeters();

        double angleToCenter = center.bearingTo(coord);

        double distancePixels = distanceMeters * metersToPixels;
        //qDebug()<<distancePixels;
        QPointF center(distancePixels*sin(angleToCenter),distancePixels*cos(angleToCenter)*-1);
        poly.append(QPointF(center.x()+width()/2,center.y()+height()/2));
        //painter.drawPoint(center.x()+width()/2,center.y()+height()/2);
    }
    painter.drawPolygon(poly);

    painter.setPen(QPen(trailCol));
    poly.clear();
    foreach (Coord coord, pFac->getTaskPoints()) {
        double distanceMeters = center.distanceSphere(coord).toMeters();

        double angleToCenter = center.bearingTo(coord);

        double distancePixels = distanceMeters * metersToPixels;
        //qDebug()<<distancePixels;
        QPointF center(distancePixels*sin(angleToCenter),distancePixels*cos(angleToCenter)*-1);
        poly.append(QPointF(center.x()+width()/2,center.y()+height()/2));
        //painter.drawPoint(center.x()+width()/2,center.y()+height()/2);
    }
    painter.drawPolyline(poly);

    if(pFac->getAreaComputed() == true)
    {
        QPen pen;
        pen.setColor(triangleCol);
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
    }

    //Drawing OLC optimisation result
    painter.save();
    painter.setPen(triangleCol);
    poly.clear();

    foreach (Coord coord, pOLC->getOptimisedPoints(CContestMgr::TYPE_FAI_3_TPS)) {
        double distanceMeters = center.distanceSphere(coord).toMeters();

        double angleToCenter = center.bearingTo(coord);

        double distancePixels = distanceMeters * metersToPixels;
        QPointF center(distancePixels*sin(angleToCenter),distancePixels*cos(angleToCenter)*-1);
        poly.append(QPointF(center.x()+width()/2,center.y()+height()/2));
    }
    QPen pen;
    pen.setColor(Qt::white);
    pen.setWidth(4);
    painter.setPen(pen);
    painter.drawPolyline(poly);
    pen.setColor(triangleCol);
    pen.setWidth(2);
    painter.setPen(pen);
    painter.drawPolyline(poly);
    painter.restore();

    if(pFac->getMinKm()>0)
    {
        const float FAIk = 1.6;
        PixelStr::drawStr(150,2,QString::number(pFac->getMinKm()*FAIk,'f',2)+"/"+QString::number(pFac->getMaxKm()*FAIk,'f',2)+"p",14,painter);
    }

    QPainter painter2(this);
    int _xc = width() / 2;
    int _yc = height() / 2;

    double lineOffsetX = 600 * sin(pTask->getCourse().toRadians());
    double lineOffsetY = 600 * cos(pTask->getCourse().toRadians());


    painter2.drawLine(width()/2,
                      height()/2,
                      width()/2+lineOffsetX,
                      height()/2-lineOffsetY
                      );

    int h1 = 6, h2 = 2, h3 = 6, wd = 5;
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

    MapScaleIndicator mapScale(this);
    mapScale.setMetersToPixels(metersToPixels);
    mapScale.setTargetWidth(50);
    mapScale.paint(5,height()-14);

    // In zoom mode the two buttons that change the scale label themselves.
    if (gotFocus)
        ButtonHints::drawZoomHints(this, painter2);
}

void TrianglePlot::paintDemo()
{
    const auto s=mDemoHistory->snapshot();
    QPainter painter(this); painter.fillRect(rect(),Qt::white);
    if (!s.positionValid) { painter.drawText(rect(),Qt::AlignCenter,"--"); return; }
    Coord center; center.setLat(s.latitude); center.setLon(s.longitude);
    QPolygonF poly;
    if (s.olcAvailable) {
        for (const auto &point : s.olcPoints) {
            Coord coord; coord.setLat(point.latitude); coord.setLon(point.longitude);
            const double distance=center.distanceSphere(coord).toMeters()*_metersToPixels;
            const double bearing=center.bearingTo(coord);
            poly<<QPointF(width()/2+distance*sin(bearing),height()/2-distance*cos(bearing));
        }
        // Same optimized 3TP polyline and contrast pens as the LIVE widget.
        const QColor triangleCol = BoxColours::resolveIndicatorColor(
            mUiElementDescriptor.triangleColor, mUiElementDescriptor.colourPanel, mUiElementDescriptor.colorMode, true);
        painter.setPen(QPen(Qt::white,4)); painter.drawPolyline(poly);
        painter.setPen(QPen(triangleCol,2)); painter.drawPolyline(poly);
        painter.drawText(5,16,"OLC 3TP "+QString::number(s.olcDistanceM/1000,'f',2)+"km");
    } else painter.drawText(5,16,"OLC 3TP --");
    painter.drawText(5,32,"Task / FAI guidance --");
    painter.setPen(QPen(Qt::black,2)); painter.setBrush(Qt::white);
    painter.drawEllipse(QPoint(width()/2,height()/2),9,9);
    if (s.courseValid) {
        double angle=s.courseDegrees*M_PI/180;
        painter.drawLine(QPointF(width()/2,height()/2),
            QPointF(width()/2+600*sin(angle),height()/2-600*cos(angle)));
        QPolygonF arrow; arrow<<QPointF(0,-6)<<QPointF(-5,6)<<QPointF(0,2)<<QPointF(5,6);
        QTransform t; t.translate(width()/2,height()/2); t.rotate(s.courseDegrees);
        painter.drawPolygon(t.map(arrow));
    } else painter.drawText(5,48,"Heading --");
    if (gotFocus) ButtonHints::drawZoomHints(this,painter);
    painter.end();
    MapScaleIndicator mapScale(this); mapScale.setMetersToPixels(_metersToPixels);
    mapScale.setTargetWidth(50); mapScale.paint(5,height()-14);
}
