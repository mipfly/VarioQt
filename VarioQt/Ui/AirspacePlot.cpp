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

namespace {
// Paints a violated airspace's band in the off-screen image: blue enough to take
// the dither path of the pixel pass, with green set to tell it apart there.
const QColor ViolatedBandMark(0, 200, 255);
}
#include "AirspacePlot.h"
#include "Application/SimulationPolicy.h"
#include "Airspace/OpenAirParser.h"
#include <QWidget>
#include <QPainter>
#include <QDebug>
#include <QList>
#include <QPointF>
#include "Application/VarioQSettings.h"
#include <QDebug>
#include <QElapsedTimer>
#include <QtMath>
#include <cmath>
#include "MapScaleIndicator.h"
#include "Avionics/AircraftManager.h"
#include "Avionics/GlideManager.h"
#include "Airspace/AirspaceManager.h"
#include "Ui/Utils/PixelStr.h"
#include <algorithm>

using namespace std;

double AirSpacePlot::_metersToPixels = 0.0025;

AirSpacePlot::AirSpacePlot(UiElementDescriptor uiDescriptor, QWidget *parent, DemoFlightHistory *history):BasicUiElement(parent)
{
    mDemoHistory = history ? history : SimulationPolicy::demoHistory();
    if (mDemoHistory) connect(mDemoHistory, &DemoFlightHistory::changed, this, [this] { requestRepaint(); });
    VarioQSettings settings;

    mUiElementDescriptor = uiDescriptor;
    move(mUiElementDescriptor.possition);
    resize(uiDescriptor.with,mUiElementDescriptor.height);
    display = mUiElementDescriptor.extra1;

    double lat = settings.value("AircraftManager/LastLat", 42.21).toDouble();
    double lon = settings.value("AircraftManager/LastLon", 21.42).toDouble();

    airSpaceThreadP = &(AirspaceManager::instance().airspaceThread);
    connect(airSpaceThreadP, &AirSpaceThread::evaluationChanged, this, &AirSpacePlot::requestRepaint);
    startTimer(200);

    mapCenter.setLat(lat);
    mapCenter.setLon(lon);
    //mapCenter.setLat(45.05);
    //mapCenter.setLon(9.884);
}

void AirSpacePlot::focus()
{
    gotFocus = true;
    requestRepaint();
}

void AirSpacePlot::unfocus()
{
    gotFocus = false;
    requestRepaint();
}

void AirSpacePlot::shortPress(int btn)
{
    if(gotFocus)
    {
        if(btn == 1)
        {
            //zoom in
            _metersToPixels *= 1.8;
            if(_metersToPixels > 0.5)_metersToPixels = 0.5;
        }
        if(btn == 2)
        {
            //zoom out
            _metersToPixels /= 1.8;
            if(_metersToPixels < 0.0005)_metersToPixels = 0.0005;
        }
        requestRepaint();
    }
}

void AirSpacePlot::requestRepaint()
{
    /* This used to throttle itself by switching updates off at the end of each
       paint and back on from the timer. It cannot work: update() on a widget
       whose updates are disabled is silently dropped, so every request the
       timer made was thrown away, and between paints the widget was disabled --
       which also makes the compositor skip it when the window is rendered, so
       the page came out blank and the zoom keys did nothing. Qt already merges
       repeated update() calls into one paint event, and the 200 ms timer bounds
       the rate, so no throttle is needed. Enabling here is belt and braces, in
       case anything else ever disables them. */
    setUpdatesEnabled(true);
    update();
}

void AirSpacePlot::timerEvent(QTimerEvent *event)
{
    Q_UNUSED ( event )
    requestRepaint();
    blinkPostscale = (blinkPostscale + 1) % 5;
}

void AirSpacePlot::paintEvent(QPaintEvent *event)
{
    Q_UNUSED ( event )
    if (mDemoHistory && mDemoHistory->demoActive()) { paintDemo(); return; }
    if (!AircraftManager::instance().aircraft.legacyFlightOutputsAllowed()) {
        QPainter unavailable(this); PixelStr::drawCentered(rect(), "--", unavailable); return;
    }
    const auto &aircraft = AircraftManager::instance().aircraft;
    course = aircraft.course().toDegrees();
    qDebug() << QTime::currentTime().toString();
    QPainter painter(this);
    bool airspaceFrontUp = AirspaceManager::instance().airspaceThread.getAirspaceFrontUp();

    QMutexLocker geometryLock(&airSpaceThreadP->accessible);
    using EvaluationState = AirSpaceThread::Evaluation::State;
    const auto evaluationState = airSpaceThreadP->evaluation().state;
    const bool evaluationAvailable = evaluationState != EvaluationState::Unavailable;
    const bool hasConflict = evaluationState == EvaluationState::Conflict;
    _p = airSpaceThreadP->_p;
    if (!_p) {
        // Nothing loaded (no airspace file selected). In the bitmap font, and
        // with the zoom hints whenever zoom mode is on, so it never looks hung.
        PixelStr::drawCentered(rect(), tr("No airspace"), painter);
        if (gotFocus)
            ButtonHints::drawZoomHints(this, painter);
        return;
    }
    mapCenter = aircraft.available(FlightDataRouter::Field::Coordinate) ? aircraft.coord()
                                                                        : airSpaceThreadP->mapCenter;

    painter.setPen(QPen(QColor("black")));
    int i;
    const int W = width();
    const int H = height();

    QImage image(W, H, QImage::Format_RGB32);
    QImage imageBlack(W, H, QImage::Format_RGB32);
    QImage imageResult(W, H, QImage::Format_RGB32);

    imageResult.fill(QColor(Qt::white).rgb());

    QPainter paint;
    QPainter paintBlack;
    paint.begin(&image);
    paintBlack.begin(&imageBlack);
    image.fill(QColor(Qt::white).rgb());
    paintBlack.fillRect(0,0,W,H,Qt::white);

    if(_p->repathRequired(mapCenter,_metersToPixels))
    {
        //the band is now stroked+clipped at paint time, so no precomputed inset
        //is needed -- only the airspace paths have to be recomputed here
        _p->repathPath(mapCenter,_metersToPixels);
    }

    QPen pen(Qt::blue, 3);
    paint.setPen(pen);

    int translateX,translateY;
    translateX = 0;//width()/2;
    translateY = 0;//height()/2;

    //determine distance to circle center
    double distanceMeters = mapCenter.distanceSphere(_p->getPathCenter()).toMeters();

    double angleToCenter = mapCenter.bearingTo(_p->getPathCenter());

    double distancePixels = distanceMeters * _metersToPixels;
    //qDebug()<<distancePixels;

    translateX += distancePixels*sin(angleToCenter);
    translateY += distancePixels*cos(angleToCenter) *-1;

    //first paint all airspaces: draw a hatched band hugging the inside of the
    //airspace line.  Stroke the outline with a thick pen -- Qt's stroker builds
    //a fully correct offset (all joins, concavities and self-touching handled,
    //no spikes with a round join) -- and clip to the polygon interior so only
    //the inside half of the stroke survives.  This replaces the hand-rolled
    //polygon inset, which left holes where its inner contour self-intersected.
    const int kBandPx = 10;   //stroke width; half (5px) lands inside the outline
    for(i=0;i<_p->airSpaceUnits.count();i++)
    {
        if(!_p->airSpaceUnits[i].isDrawable() || _p->airSpaceUnits[i].getALowMeters() > airSpaceThreadP->getDrawHLimit())continue;
        QPainterPath pp = _p->airSpaceUnits[i].path.translated(translateX,translateY);
        QTransform t;
        if(airspaceFrontUp)t.rotate(-course);
        QPainterPath mapped = t.map(pp).translated(width()/2,height()/2);
        QPen bandPen(Qt::blue, kBandPx);
        bandPen.setJoinStyle(Qt::RoundJoin);
        paint.save();
        paint.setClipPath(mapped);
        paint.setPen(bandPen);
        paint.setBrush(Qt::NoBrush);
        paint.drawPath(mapped);
        paint.restore();
    }
    // Proximity conflicts flash their whole interior dotted, one frame in five.
    if (hasConflict && blinkPostscale == 0)
    {
        QTransform rotation;
        if (airspaceFrontUp)
            rotation.rotate(-course);
        for (const AirSpace &airspace : qAsConst(_p->airSpaceUnits)) {
            if (!airspace.isDrawable() || airspace.getALowMeters() > airSpaceThreadP->getDrawHLimit())
                continue;
            const auto level = airspace.getDistance();
            if (level != AirSpaceDistanceType::NEAR && level != AirSpaceDistanceType::VERYNEAR)
                continue;
            const auto path = airspace.path.translated(translateX, translateY);
            paint.fillPath(rotation.map(path).translated(W / 2, H / 2), QBrush(Qt::blue));
        }
    }
    // Violated airspaces: their dotted edge band flashes a red overlay, on the
    // same beat as the proximity fill (drawn last so it stays on top where
    // airspaces overlap). The band is marked with ViolatedBandMark here and
    // turned into red-under-the-dots in the pixel pass below.
    if (hasConflict && blinkPostscale == 0)
    {
        for (const AirSpace &airspace : qAsConst(_p->airSpaceUnits)) {
            if (!airspace.isDrawable() || airspace.getALowMeters() > airSpaceThreadP->getDrawHLimit()
                    || airspace.getDistance() != AirSpaceDistanceType::VIOLATED)
                continue;
            QTransform t;
            if (airspaceFrontUp) t.rotate(-course);
            const QPainterPath mapped = t.map(airspace.path.translated(translateX, translateY))
                                            .translated(width() / 2, height() / 2);
            QPen bandPen(ViolatedBandMark, kBandPx);
            bandPen.setJoinStyle(Qt::RoundJoin);
            paint.save();
            paint.setClipPath(mapped);
            paint.setPen(bandPen);
            paint.setBrush(Qt::NoBrush);
            paint.drawPath(mapped);
            paint.restore();
        }
    }

    //only compute airspace view intersections if they are to be displayed
    if(display=="side")
    {
        QPainterPath viewLine;
        viewLine.addRect(-100,0,600,1);
        QTransform viewLineTr;
        viewLineTr.rotate(course-90);
        viewLine = viewLineTr.map(viewLine);
        for(i=0;i<_p->airSpaceUnits.count();i++)
        {
            if(!_p->airSpaceUnits[i].isDrawable() || _p->airSpaceUnits[i].getALowMeters() > airSpaceThreadP->getDrawHLimit())continue;
            QPainterPath pp = _p->airSpaceUnits[i].path.translated(translateX,translateY);
            QTransform t;
            if(airspaceFrontUp)t.rotate(-course);
            QPainterPath intersect = viewLine.intersected(pp);

            QTransform intersectRotate;
            intersectRotate.rotate(90-course);
            _p->airSpaceUnits[i].sideView = intersectRotate.map(intersect);
            //for(int ii=0;ii<_p->airSpaceUnits[i].sideView.elementCount();ii++)
            //{
            //    QPainterPath::Element e = _p->airSpaceUnits[i].sideView.elementAt(ii);
            //qDebug()<<"Element-nr.: "<<ii<<" Type:"<<e.type<<" x="<<e.x<<" y="<<e.y;
            //}
            paint.drawPath(t.map(pp).translated(width()/2,height()/2));
        }
    }
    pen = QPen(Qt::black, 3);
    paint.setPen(pen);
    for(i=0;i<_p->airSpaceUnits.count();i++)
    {

        if(!_p->airSpaceUnits[i].isDrawable() || _p->airSpaceUnits[i].getALowMeters() > airSpaceThreadP->getDrawHLimit())continue;
        QPainterPath pp = _p->airSpaceUnits[i].path.translated(translateX,translateY);
        QTransform t;
        if(airspaceFrontUp)t.rotate(-course);
        paint.drawPath(t.map(pp).translated(width()/2,height()/2));
    }

    if(display=="side")
    {
        paintSideView(paint,paintBlack,hasConflict);
    }


    const uchar* rgb = image.constBits();
    const uchar* rgbBlack = imageBlack.constBits();
    uint32_t* rgbResult = (uint32_t*)imageResult.constBits();

    const QColor violationCol = BoxColours::resolveIndicatorColor(
        mUiElementDescriptor.violationColor, mUiElementDescriptor.colourPanel, mUiElementDescriptor.colorMode, true);
    const QColor airspaceCol = BoxColours::resolveIndicatorColor(
        mUiElementDescriptor.airspaceColor, mUiElementDescriptor.colourPanel, mUiElementDescriptor.colorMode);
    const QColor gliderCol = BoxColours::resolveIndicatorColor(
        mUiElementDescriptor.gliderColor, mUiElementDescriptor.colourPanel, mUiElementDescriptor.colorMode);
    // Airspace interior: black dots on every panel by default; a solid band only
    // when the UI file asks for a violationColor. (What red is used for here is
    // still to be decided.)
    const bool useChromaticBand = (mUiElementDescriptor.violationColor != UiElementDescriptor::BoxColour::Unset)
        && UiColorPolicy::xmlChromaticAllowed(mUiElementDescriptor.colourPanel, mUiElementDescriptor.colorMode);

    for(int x=0;x<W;x++)
    {
        for(int y=0;y<H;y++)
        {
            int pixelOffset = (y*W+x)*4;
            //qDebug()<<rgb[pixelOffset]<<" "<<rgb[pixelOffset+1]<<" "<<rgb[pixelOffset+2]<<" "<<rgb[pixelOffset+3];

            //check for red color value to move on faster
            if(rgbBlack[pixelOffset+2] > 20 && rgb[pixelOffset+2] > 20)continue;

            //blue line
            if(rgb[pixelOffset] < 20 || rgbBlack[pixelOffset] < 20)
            {
                //painter.drawPoint(i,j);
                rgbResult[pixelOffset/4]=0;
                continue;
            }
            else if(rgb[pixelOffset+1] > 100)
            {
                // Violated band (ViolatedBandMark): the usual dots, red in between.
                // Red is black on the mono panel, so there the band is solid black.
                rgbResult[pixelOffset/4] = ((x+y)%2) ? 0 : DisplayColors::alertColor().rgb();
                continue;
            }
            else if(useChromaticBand)
            {
                // A configured violationColor gives a solid band; otherwise the dither below.
                rgbResult[pixelOffset/4]=violationCol.rgb();
                continue;
            }
            else
            {
                if((x+y)%2)
                {
                    //painter.drawPoint(i,j);
                    rgbResult[pixelOffset/4]=0;
                    continue;
                }
            }
        }
    }

    if (airspaceCol != Qt::black) {
        QPainter contourPaint(&imageResult);
        if (display == "side")
            contourPaint.setClipRect(0, 0, W, qMax(0, H - 80));
        contourPaint.setPen(QPen(airspaceCol, 3));
        for (i = 0; i < _p->airSpaceUnits.count(); i++) {
            if (!_p->airSpaceUnits[i].isDrawable() || _p->airSpaceUnits[i].getALowMeters() > airSpaceThreadP->getDrawHLimit()) continue;
            QPainterPath pp = _p->airSpaceUnits[i].path.translated(translateX, translateY);
            QTransform t;
            if (airspaceFrontUp) t.rotate(-course);
            contourPaint.drawPath(t.map(pp).translated(width() / 2, height() / 2));
        }
    }

    painter.drawImage(0,0,imageResult);

    painter.setBrush(gliderCol);
    painter.drawEllipse(width()/2-4,height()/2-4,8,8);

    //painter.setFont(Vario::get8pxFont());
    painter.setPen(QColor("white"));

    const QBrush violationBar(violationCol);
    if(hasConflict && display=="violated")
    {
        int violationNumber = 1;
        //painter.fillRect(1,height()-10*violationNumber,width(),10,QBrush("black"));
        for(i=0;i<_p->airSpaceUnits.count();i++)
        {
            if(_p->airSpaceUnits[i].getDistance() == AirSpaceDistanceType::VIOLATED)
            {
                //found one violated airspace
                // M7D (BRW): violation bars are red on RBW, black on mono.
                painter.fillRect(0,height()-10*violationNumber,width(),10,violationBar);

                QString msg;

                msg = OpenAirParser::airSpaceClassToString(_p->airSpaceUnits[i].aClass);
                msg += ":";
                msg += _p->airSpaceUnits[i].aLowStr + "->"+_p->airSpaceUnits[i].aHiStr;
                painter.drawText(0,height()-10*(violationNumber-1),msg);
                violationNumber++;

                painter.fillRect(0,height()-10*violationNumber,width(),10,violationBar);
                painter.drawText(0,height()-10*(violationNumber-1),_p->airSpaceUnits[i].aName);
                violationNumber++;
            }
        }
    }

    geometryLock.unlock();
    // In zoom mode the two buttons that change the scale label themselves,
    // against the edge of the case they sit on.
    if(gotFocus)
        ButtonHints::drawZoomHints(this, painter);


    painter.save();
    painter.setPen(Qt::black);
    painter.setBrush(Qt::NoBrush);
    int _xc = width() / 2;
    int _yc = height() / 2;

    double lineOffsetX;
    double lineOffsetY;
    if(!airspaceFrontUp)
    {
        lineOffsetX = 600 * sin(course * M_PI / 180);
        lineOffsetY = 600 * cos(course * M_PI / 180);
    }
    else
    {
        lineOffsetX = 600 * sin(0 * M_PI / 180);
        lineOffsetY = 600 * cos(0 * M_PI / 180);
    }
    painter.drawLine(width()/2,
                      height()/2,
                      width()/2+lineOffsetX,
                      height()/2-lineOffsetY
                      );

    int h1 = 6, h2 = 2, h3 = 6, wd = 5;
    //int h1 = 5, h2 = 3, h3 = 5, wd = 3;
    QPoint arrPts[] { {_xc, _yc-h1}, {_xc-wd, _yc+h3}, {_xc, _yc+h2}, {_xc+wd, _yc+h3} };
    float angle;
    if(!airspaceFrontUp)
    {
        angle =  ( course * M_PI ) / 180;
    }
    else
    {
        angle =  ( 0 * M_PI ) / 180;
    }

    for  (QPoint &pt : arrPts) {
        qreal oldX = qreal(pt.x() - _xc);
        qreal oldY = qreal(pt.y() - _yc);

        int x = int(oldX * qCos(angle) - oldY * qSin(angle));
        int y = int(oldY * qCos(angle) + oldX * qSin(angle));

        pt.setX(x + _xc);
        pt.setY(y + _yc);
    }

    painter.setBrush(Qt::white);
    painter.drawEllipse(QPoint(width()/2,height()/2),9,9);

    painter.setPen(QPen(gliderCol, 2));
    painter.drawPolygon(arrPts, 4);

    painter.restore();

    MapScaleIndicator mapScale(this);
    mapScale.setMetersToPixels(_metersToPixels);
    mapScale.setUnit(unit);
    mapScale.setTargetWidth(50);
    mapScale.paint(painter,5,0);

    if(display=="side" && evaluationAvailable)
    {
        paintAirspaceLocal(painter);
    }

    if (!evaluationAvailable) {
        const int labelHeight = 18;
        const QRect label(0, height() - labelHeight, width(), labelHeight);
        painter.fillRect(label, Qt::white);
        painter.setPen(Qt::black);
        PixelStr::drawCentered(label, tr("Airspace unavailable"), painter, 14);
    }

}

void AirSpacePlot::paintSideView(QPainter &paint,QPainter &paintBlack, bool hasConflict)
{
    //painter.drawImage(0,0,image);
    int i;
    const int W = width();
    const int H = height();
    paint.fillRect(0,H-80,W,80,Qt::white);

    float maxDrawCeiling = airSpaceThreadP->getDrawHLimit();

    paintBlack.setPen(Qt::DotLine);
    for(int i=1;i<=maxDrawCeiling;i+=1000)
    {
        int diffY = (i / maxDrawCeiling) * 80;
        paintBlack.drawLine(0,H-diffY,W,H-diffY);
    }

    for(i=0;i<_p->airSpaceUnits.count();i++)
    {
        if(!_p->airSpaceUnits[i].isDrawable() || _p->airSpaceUnits[i].getALowMeters() > airSpaceThreadP->getDrawHLimit())continue;
        int xMin = 10000;
        int xMax = -10000;
        for(int elementIndex=0;elementIndex<_p->airSpaceUnits[i].sideView.elementCount();elementIndex++)
        {
            QPainterPath::Element e = _p->airSpaceUnits[i].sideView.elementAt(elementIndex);
            //qDebug()<<"Element-nr.: "<<elementIndex<<" Type:"<<e.type<<" x="<<e.x<<" y="<<e.y;
            if(e.type == 0)//move command
            {
                if(xMin != 10000 || xMax != -10000)
                {
                    paintAirspaceSide(i,xMin,xMax,paint,paintBlack,hasConflict);
                    xMin = 10000;
                    xMax = -10000;
                }
            }
            else
            {
                xMin = min(e.x,(qreal)xMin);
                xMax = max(e.x,(qreal)xMax);
            }
        }
        if(xMin != 10000 || xMax != -10000)
        {
            paintAirspaceSide(i,xMin,xMax,paint,paintBlack,hasConflict);
        }
    }

}

QString AirSpacePlot::getDisplay() const
{
    return display;
}

void AirSpacePlot::setDisplay(const QString &value)
{
    if(value == "")
        display = "none";
    else
        display = value;
}

void AirSpacePlot::paintAirspaceSide(int airspaceId, int xMin, int xMax, QPainter &painter,
                                    QPainter &painterBlack, bool hasConflict)
{
    const int W = width();
    const int H = height();
    int offsetX = 10;
    float div = airSpaceThreadP->getDrawHLimit()/80;
    int top = _p->airSpaceUnits[airspaceId].getAHiMeters()/div;
    int bottom = _p->airSpaceUnits[airspaceId].getALowMeters()/div;
    if(top>80)top = 80;
    if(bottom>80)bottom=80;
    if(hasConflict && _p->airSpaceUnits[airspaceId].getDistance()==VIOLATED)
    {
        painter.setPen(QPen(QBrush(Qt::black),4));
        painter.drawRect(xMin+offsetX+2,H-top+2,xMax-xMin-4,top-bottom-4);
    }
    else
    {
        painter.setPen(QPen(QBrush(Qt::blue),4));
        painter.drawRect(xMin+offsetX+2,H-top+2,xMax-xMin-4,top-bottom-4);
    }

    painterBlack.setPen(QPen(QBrush(Qt::black),2));
    painterBlack.drawRect(xMin+offsetX,H-top,xMax-xMin,top-bottom);

    painterBlack.setPen(QPen(QBrush(Qt::black),1));
    PixelStr::drawStr((xMin+min(xMax,W))/2,H-top+2,_p->airSpaceUnits[airspaceId].aName.left(7),14,painterBlack,Qt::AlignHCenter);
    //painter.drawRect(xMin,320-top,xMax-xMin,top-bottom);
}

void AirSpacePlot::paintAirspaceLocal(QPainter &paint)
{
    //draw local
    paint.save();
    paint.fillRect(0,height()-80,10,80,Qt::white);
    float maxDrawCeiling = airSpaceThreadP->getDrawHLimit();
    float myHeight = AircraftManager::instance().aircraft.mslHeight().toMeters();
    float glide = GlideManager::instance().glide();
    int diffY = (myHeight / maxDrawCeiling) * 80;
    if(glide<0)glide = 10000000;
    int diffY10Km = ((myHeight-(1/glide) * 10000) / maxDrawCeiling) * 80;

    QPoint p(10,height()-diffY);
    QPoint p10km(10000*_metersToPixels,height()-diffY10Km);
    QPainterPath path;
    path.moveTo(p);
    path.lineTo(QPoint(p.x()-7,p.y()-7));
    path.lineTo(QPoint(p.x()-7,p.y()+7));
    path.lineTo(p);
    paint.fillPath(path,Qt::black);
    paint.setPen(QPen(QBrush(Qt::black),2));
    paint.drawLine(p.x(),p.y(),p10km.x(),p10km.y());
    paint.restore();
}

QString AirSpacePlot::getUnit() const
{
    return unit;
}

void AirSpacePlot::setUnit(const QString &value)
{
    unit = value;
}

// DEMO shares immutable OpenAir geometry/configuration, never the worker's
// LIVE-derived drawable/distance/path/sideView caches or warning side effects.
void AirSpacePlot::paintDemo()
{
    const auto s = mDemoHistory->snapshot();
    QPainter painter(this);
    painter.fillRect(rect(),Qt::white);
    if (!s.positionValid) { PixelStr::drawCentered(rect(), "--", painter); return; }
    Coord center; center.setLat(s.latitude); center.setLon(s.longitude);
    if (!airSpaceThreadP->accessible.tryLock()) {
        painter.drawText(rect(),Qt::AlignCenter,"Airspace --"); return;
    }
    // Copy-on-write snapshot before releasing the worker lock. No LIVE path
    // mutation and no waiting for its potentially long processing cycle.
    const bool loaded = airSpaceThreadP->_p != nullptr;
    const QList<AirSpace> spaces = loaded ? airSpaceThreadP->_p->airSpaceUnits : QList<AirSpace>();
    airSpaceThreadP->accessible.unlock();
    const bool frontUp = airSpaceThreadP->getAirspaceFrontUp() && s.courseValid;
    const double ceiling = airSpaceThreadP->getDrawHLimit();
    QTransform rotation;
    if (frontUp) rotation.rotate(-s.courseDegrees);
    const int bandPx = 10;
    QVector<QRectF> sections;
    const QColor violationCol = BoxColours::resolveIndicatorColor(
        mUiElementDescriptor.violationColor, mUiElementDescriptor.colourPanel, mUiElementDescriptor.colorMode, true);
    const QColor airspaceCol = BoxColours::resolveIndicatorColor(
        mUiElementDescriptor.airspaceColor, mUiElementDescriptor.colourPanel, mUiElementDescriptor.colorMode);
    const QColor gliderCol = BoxColours::resolveIndicatorColor(
        mUiElementDescriptor.gliderColor, mUiElementDescriptor.colourPanel, mUiElementDescriptor.colorMode);
    // Airspace interior: black dots on every panel by default; a solid band only
    // when the UI file asks for a violationColor. (What red is used for here is
    // still to be decided.)
    const bool useChromaticBand = (mUiElementDescriptor.violationColor != UiElementDescriptor::BoxColour::Unset)
        && UiColorPolicy::xmlChromaticAllowed(mUiElementDescriptor.colourPanel, mUiElementDescriptor.colorMode);

    for (AirSpace space : spaces) {
        if (airSpaceThreadP->getIgnoreClass(space.aClass)
                || airSpaceThreadP->isIgnored(space.aFile,space.aName)
                || space.getALowMeters() > ceiling) continue;
        space.computePath(center,_metersToPixels); // existing pure projection
        const auto path = rotation.map(space.path).translated(width()/2,height()/2);
        painter.save(); painter.setClipPath(path);
        QPen band(Qt::black,bandPx,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin);
        // As the live view: solid band only for a configured violationColor, else the dither.
        band.setBrush(useChromaticBand ? QBrush(violationCol)
                                       : QBrush(Qt::black,Qt::Dense4Pattern));
        painter.setPen(band); painter.setBrush(Qt::NoBrush); painter.drawPath(path);
        painter.restore(); painter.setPen(QPen(airspaceCol,3)); painter.drawPath(path);
        // Equivalent course-line cross section, computed from this recorded
        // position. GND-relative limits require terrain and remain unavailable.
        if (display=="side" && s.courseValid && ceiling>0
                && space.getALowType()!=GND && space.getAHiType()!=GND
                && space.getALowType()!=NotSet && space.getAHiType()!=NotSet) {
            QPainterPath line; line.addRect(-100,0,600,1);
            QTransform along; along.rotate(s.courseDegrees-90);
            QTransform back; back.rotate(90-s.courseDegrees);
            const auto cut=back.map(along.map(line).intersected(space.path));
            for (const auto &part : cut.toSubpathPolygons()) {
                const QRectF bounds=part.boundingRect();
                const double top=qBound(0.0,space.getAHiMeters()/ceiling*80,80.0);
                const double bottom=qBound(0.0,space.getALowMeters()/ceiling*80,80.0);
                sections.append(QRectF(bounds.left()+10,height()-top,bounds.width(),top-bottom));
            }
        }
    }
    if (display=="side") {
        painter.fillRect(0,height()-80,width(),80,Qt::white);
        painter.setPen(QPen(Qt::black,2));
        for (const auto &section : sections) painter.drawRect(section);
    }
    // Heading line/ownship have the same semantics as LIVE, not a raw trail.
    painter.setPen(QPen(Qt::black,2)); painter.setBrush(Qt::white);
    painter.drawEllipse(QPoint(width()/2,height()/2),9,9);
    if (s.courseValid) {
        const double radians=(frontUp ? 0 : s.courseDegrees)*M_PI/180;
        painter.drawLine(QPointF(width()/2,height()/2),
            QPointF(width()/2+600*sin(radians),height()/2-600*cos(radians)));
        QPolygonF arrow; arrow<<QPointF(0,-6)<<QPointF(-5,6)<<QPointF(0,2)<<QPointF(5,6);
        QTransform own; own.translate(width()/2,height()/2); own.rotate(frontUp?0:s.courseDegrees);
        painter.setPen(QPen(gliderCol, 2));
        painter.drawPolygon(own.map(arrow));
    }
    if (display=="side") {
        // GGA gives GPS MSL altitude; no LIVE baro/glide or terrain substitution.
        if (s.gpsAltitudeValid && ceiling>0) {
            double y=height()-qBound(0.0,s.gpsAltitudeM/ceiling*80,80.0);
            painter.drawLine(QPointF(0,y),QPointF(10,y));
        }
        painter.drawText(12,height()-4,"GPS altitude / glide -- / AGL --");
    }
    if (!loaded) painter.drawText(5,30,"Airspace --");
    if (!s.courseValid) painter.drawText(5,45,"Heading --");
    if (display=="violated") painter.drawText(5,height()-20,"Warnings --");
    if (gotFocus) ButtonHints::drawZoomHints(this,painter);
    MapScaleIndicator mapScale(this); mapScale.setMetersToPixels(_metersToPixels);
    mapScale.setUnit(unit); mapScale.setTargetWidth(50); mapScale.paint(painter,5,0);
}
