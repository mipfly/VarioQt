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

#include "AltitudePlot.h"
#include <QPainter>
#include <QtDebug>
#include <qmath.h>

#include "Ui/Utils/ChamferUtils.h"
#include "Ui/Utils/BoxColourScheme.h"
#include "Ui/Utils/PixelStr.h"
#include "Application/ApplicationManager.h"
#include "Avionics/AircraftManager.h"

AltitudePlot::AltitudePlot(UiElementDescriptor uiDescriptor, QWidget *parent) : BasicUiElement(parent)
{
    mUiDescriptor = uiDescriptor;
    move(uiDescriptor.possition);
    resize(uiDescriptor.with,uiDescriptor.height);
    startTimer(500);
    show();
    repaint();
}


void AltitudePlot::paintEvent(QPaintEvent *event) {
    Q_UNUSED ( event )
    QPainter painter(this);
    if (!AircraftManager::instance().aircraft.legacyFlightOutputsAllowed()) {
        painter.drawText(rect(), Qt::AlignCenter, "--"); return;
    }

    const QList<FlightTrailPoint> &trail = AircraftManager::instance().flightTrail.trail();

    int numElements = trail.count();
    if(numElements==0)return;

    numElements = mMaxPoints;

    const int W = width(), H = height();
    const QVector<LocalChamfer> lc =
        ChamferUtils::computeLocalChamfers(pos().x(), pos().y(), W, H,
                                           ApplicationManager::instance().landscapeMode());
    if (!lc.isEmpty())
        ChamferUtils::applyClipPath(painter, W, H, lc);

    float vRez = ((float)H / 2) / 100;

    Height lastElement = trail.last().height;

    QList<QPoint> graphPoints;

    int count = 0;

    const QColor trailCol = BoxColours::resolveIndicatorColor(
        mUiDescriptor.trailColor, mUiDescriptor.colourPanel, mUiDescriptor.colorMode);
    painter.setPen(QPen(trailCol, 2));

    for(int i=qMax(trail.count()-numElements,0);i<trail.count();i++) {
        QPoint graphicPoint(count*W/numElements,((lastElement.toMeters()-trail.at(i).height.toMeters())*vRez + H/2));
        count++;
        graphPoints.append(graphicPoint);
    }

    for(int i = 1;i<graphPoints.count();i++)
    {
        painter.drawLine(graphPoints[i-1],graphPoints[i]);
    }

    painter.setPen(QPen(Qt::black, 1));

    int botLabelX = lc.isEmpty() ? 2 : qMax(2, ChamferUtils::minLeftX(lc, H - 16, 14, H));
    int topLabelX = lc.isEmpty() ? 2 : qMax(2, ChamferUtils::minLeftX(lc, 2,      14, H));

    if(mUiDescriptor.unit == "ft")
    {
        PixelStr::drawStr(botLabelX, H - 16, QString::number(lastElement.toFeets() - 100,'f',0)+" ft", 14, painter, Qt::AlignLeft);
        PixelStr::drawStr(topLabelX, 2,      QString::number(lastElement.toFeets() + 100,'f',0)+" ft", 14, painter, Qt::AlignLeft);
    }
    else
    {
        PixelStr::drawStr(botLabelX, H - 16, QString::number(lastElement.toMeters() - 100,'f',0)+" m", 14, painter, Qt::AlignLeft);
        PixelStr::drawStr(topLabelX, 2,      QString::number(lastElement.toMeters() + 100,'f',0)+" m", 14, painter, Qt::AlignLeft);
    }
}


void AltitudePlot::timerEvent(QTimerEvent *event) {
    Q_UNUSED ( event )
    update();
}
