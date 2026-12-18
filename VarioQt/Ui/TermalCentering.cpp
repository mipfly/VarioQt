#include "TermalCentering.h"
#include "Application/SimulationPolicy.h"

#include <QPainter>
#include <QDebug>
#include <QtMath>

#include "Application/ApplicationManager.h"
#include "Avionics/AircraftManager.h"
#include "Avionics/WindManager.h"
#include "Avionics/ThermalMap.h"
#include "Ui/Utils/PixelStr.h"
#include "Ui/Utils/BoxColourScheme.h"
#include "Ui/Utils/DisplayColors.h"

namespace
{
double amap(double x, double in_min, double in_max, double out_min, double out_max)
{
    return (x - in_min) * (out_max - out_min) / (in_max - in_min) + out_min;
}
QList<FlightTrailPoint> demoTrail(const DemoFlightHistory::Snapshot &state)
{
    QList<FlightTrailPoint> result;
    for (const auto &sample : state.points) {
        Coord c; c.setLat(sample.latitude); c.setLon(sample.longitude);
        FlightTrailPoint point(c, Speed(sample.verticalSpeedMps), Height::fromMeters(sample.altitudeM));
        point.tMs = sample.utcMs; result.append(point);
    }
    return result;
}
int visibleStart(const QList<FlightTrailPoint> &trail, qint64 now, qint64 windowMs)
{
    int start = 0;
    while (start < trail.size() && (trail[start].tMs < 0 || trail[start].tMs < now - windowMs)) ++start;
    return start;
}
Coord drifted(const FlightTrailPoint &point, qint64 now, bool windComp, const ThermalWindFlow &wind)
{
    Coord position = point.possition;
    const double speed = std::hypot(wind.x, wind.y);
    if (windComp && speed > 0 && now > point.tMs)
        position.translateTo(speed * double(now - point.tMs) / 1000.0, std::atan2(wind.y, wind.x));
    return position;
}
#define constrain(amt,low,high) ((amt)<(low)?(low):((amt)>(high)?(high):(amt)))
}


TermalCentering::TermalCentering(UiElementDescriptor uiDescriptor, QWidget *parent, DemoFlightHistory *demo)
    : BasicUiElement(parent), mDemo(demo ? demo : SimulationPolicy::demoHistory())
{
    auto &aircraft = AircraftManager::instance().aircraft;
    mSourceRouter = aircraft.flightDataRouter();
    if (mSourceRouter) {
        connect(mSourceRouter, &FlightDataRouter::sourceResetRequired, this,
                [this](quint64) { resetVisualState(); mCourseKnown = false; update(); }, Qt::DirectConnection);
        connect(mSourceRouter, &QObject::destroyed, this,
                [this] { resetVisualState(); mCourseKnown = false; update(); }, Qt::DirectConnection);
    }
    mUiElementDescriptor = uiDescriptor;
    move(mUiElementDescriptor.possition);
    resize(uiDescriptor.with,mUiElementDescriptor.height);

    connect(&aircraft, &Aircraft::courseChanged, this, [this](Angle) { refreshSource(); });
    connect(&aircraft, &Aircraft::coordChanged, this, [this](Coord) { refreshSource(); });
    connect(&aircraft, &Aircraft::verticalSpeedChanged, this, [this](Speed) { refreshSource(); });
    connect(&aircraft, &Aircraft::primaryCompatibilityCommitted, this,
            [this](quint64) { refreshSource(); }, Qt::DirectConnection);

    if (mDemo) connect(mDemo.data(),&DemoFlightHistory::changed,this,&TermalCentering::refreshDemo);
    if ((mDemo && mDemo->demoActive())) refreshDemo();
    else refreshSource();

    mWindSockImg.load("resources/bmp/windsock.bmp");

    update();
}

void TermalCentering::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event)
    QPainter painter(this);
    const bool demo = mDemo && mDemo->demoActive();
    const auto state = mDemo ? mDemo->snapshot() : DemoFlightHistory::Snapshot();
    const Aircraft &sourceAircraft = AircraftManager::instance().aircraft;
    using F = FlightDataRouter::Field;
    const auto projected = demo ? demoTrail(state) : QList<FlightTrailPoint>();
    const auto &trail = demo ? projected : AircraftManager::instance().flightTrail.trail();
    const qint64 now = demo ? state.utcMs : ThermalMap::instance().elapsedMs();
    const bool qualified = demo ? state.positionValid && state.courseValid && state.verticalSpeedValid
        : sourceAircraft.flightProcessingAllowed() && sourceAircraft.available(F::Coordinate)
            && mCourseKnown && sourceAircraft.available(F::VerticalSpeed);
    const int startPoint = visibleStart(trail, now,
        qint64(ApplicationManager::instance().termalCenteringUiSettings.pathLengthSeconds()) * 1000);
    /* As it always was: the frame, the circle and the wind block are drawn
       whatever the data, before a fix too; only the trail needs a position,
       a course and the climb. (No "--" in Qt's smoothed system font, which
       comes out blurred on this LCD.) */
    const bool drawTrail = qualified && startPoint < trail.size();
    const double metersToPixels = demo ? mDemoMetersToPixels : mMetersToPixels;
    Coord center = sourceAircraft.coord();
    if (demo) { center.setLat(state.latitude); center.setLon(state.longitude); }
    // Live: the last real course (mCourse), also while the GNSS reports none.
    const double courseRadians = demo ? Angle::fromDegrees(state.courseDegrees).value() : mCourse.value();
    const bool windAvailable = !demo && WindManager::instance().available();
    painter.setPen(QColor(Qt::black));
    //painter.fillRect(0, 0, width(), height(), Qt::white);

    if (ApplicationManager::instance().termalCenteringUiSettings.apperance() == 0) {

        painter.drawRect(0, 0, width(), height());

        painter.drawLine(width()/2,0,width()/2,height());
        painter.drawLine(0,height()/2,width(),height()/2);
    }

    painter.drawEllipse(QPoint(static_cast<int>(width()/2),static_cast<int>(height()/2)),static_cast<int>(metersToPixels*100),static_cast<int>(metersToPixels*100));

    {
    painter.save();
    //draw wind start: sock, speed and units always, in the pixel font;
    //"--" until a wind estimate exists
    const bool mph = mUiElementDescriptor.unit=="mi/h";
    const QString windSpeed = !windAvailable ? QStringLiteral("--")
        : QString::number(mph ? WindManager::instance().windSpeed().toMilesPerHour()
                              : WindManager::instance().windSpeed().toKilometersPerHour(),'f',0);
    PixelStr::drawStr(45,1,windSpeed,22,painter);
    PixelStr::drawStr(2,21,mph ? "mi/h" : "km/h",14,painter);

    painter.drawPixmap(QPoint(1,1),mWindSockImg);

    int _xc = 31;
    int _yc = 10;

    int h1 = 6, h2 = 2, h3 = 6, wd = 5;
    //int h1 = 5, h2 = 3, h3 = 5, wd = 3;
    QPoint arrPts[] { {_xc, _yc-h1}, {_xc-wd, _yc+h3}, {_xc, _yc+h2}, {_xc+wd, _yc+h3} };

    float angleRad = WindManager::instance().windDir().value()-courseRadians+M_PI;

    for  (QPoint &pt : arrPts) {
        qreal oldX = qreal(pt.x() - _xc);
        qreal oldY = qreal(pt.y() - _yc);

        int x = -int(oldX * qCos(angleRad) + oldY * qSin(angleRad));
        int y = int(oldY * qCos(angleRad) - oldX * qSin(angleRad));

        pt.setX(x + _xc);
        pt.setY(y + _yc);
    }
    painter.setBrush(Qt::white);
    painter.drawEllipse(QPoint(31,10),9,9);

    // The arrow is relative to the heading: it needs the wind and a course.
    if (windAvailable && (demo || mCourseKnown)) {
        painter.setPen(QPen(QBrush("black"),2));
        painter.drawPolygon(arrPts, 4);
    }
    painter.setBrush(Qt::black);
    //draw wind end
    painter.restore();
    }

    if (!drawTrail)
        return;

    int i;
    Speed vSpeedMax = -1; //negative speeds are not taken into account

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

    int vSpeedCMPS = (demo ? state.verticalSpeedMps : AircraftManager::instance().aircraft.verticalSpeed().value())*100;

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

    int drawPostscale = qMax(1, ApplicationManager::instance().termalCenteringUiSettings.pointDrawPostscale());
    int drawStep = 0;
    int pathMarkerSize = ApplicationManager::instance().termalCenteringUiSettings.pathMarkerSize();
    const bool windComp = windAvailable && ApplicationManager::instance().termalCenteringUiSettings.windCompensation();

    const QColor strongClimbCol = BoxColours::resolveIndicatorColor(
        mUiElementDescriptor.strongClimbColor, mUiElementDescriptor.colourPanel, mUiElementDescriptor.colorMode, true);
    const QColor trailCol = BoxColours::resolveIndicatorColor(
        mUiElementDescriptor.trailColor, mUiElementDescriptor.colourPanel, mUiElementDescriptor.colorMode, false);
    const double strongThreshold = (std::isfinite(mUiElementDescriptor.strongClimbThreshold)
                                    && mUiElementDescriptor.strongClimbThreshold >= 0.0)
        ? mUiElementDescriptor.strongClimbThreshold : StrongClimbMps;

    for(i=startPoint;i<trail.count();i++)
    {
        if (trail.at(i).tMs < 0 || trail.at(i).tMs > now) continue;
        Coord pt = drifted(trail.at(i), now, windComp, mWind);

        if(trail.at(i).verticalSpeed>=0.1)
        {
            if(drawStep++%drawPostscale!=0)continue;
            //determine the distance and heading from center to point
            double distance = center.distanceSphere(pt).toMeters();
            double aob = center.bearingTo(pt);
            aob -= courseRadians;
            distance *= metersToPixels;
            const bool strongClimb = trail.at(i).verticalSpeed.value() > strongThreshold;
            const QColor &markerColor = strongClimb ? strongClimbCol : trailCol;
            const bool customColor = (markerColor != QColor(Qt::black));
            if (customColor) {
                painter.save();
                painter.setPen(markerColor);
                painter.setBrush(markerColor);
            } else {
                painter.setBrush(Qt::black);
            }
            painter.drawEllipse(QPoint(width()/2 + sin(aob)*distance,
                                       height()/2 - cos(aob)*distance),
                                (int)(trail.at(i).verticalSpeed.value()* 100 * vspeedScaleCMPS + 1),
                                (int)(trail.at(i).verticalSpeed.value()* 100 * vspeedScaleCMPS + 1));
            if (customColor) painter.restore();
        }
        else
        {
            //determine the distance and heading from center to point
            double distance = center.distanceSphere(pt).toMeters();
            double aob = center.bearingTo(pt);
            aob -= courseRadians;
            distance *= metersToPixels;
            const bool customTrail = (trailCol != QColor(Qt::black));
            if (customTrail) {
                painter.save();
                painter.setPen(trailCol);
                painter.setBrush(trailCol);
            } else {
                painter.setBrush(Qt::black);
            }

            if (pathMarkerSize == 1) {
                painter.drawPoint(width()/2 + sin(aob)*distance,
                                  height()/2 - cos(aob)*distance);
            } else {
                painter.drawRect(width()/2 + sin(aob)*distance, height()/2 - cos(aob)*distance, pathMarkerSize, pathMarkerSize);
            }
            if (customTrail) painter.restore();
        }
    }

}

void TermalCentering::resetVisualState()
{
    mWind.reset(); mVisualTimeMs = -1;
    mMetersToPixels = mDemoMetersToPixels = 0.5;
}

void TermalCentering::observeVisuals(const QList<FlightTrailPoint> &trail, Coord center, qint64 now, bool demo)
{
    if (trail.isEmpty() || now < 0) { resetVisualState(); return; }
    if (mVisualTimeMs >= 0 && (now < mVisualTimeMs || now - mVisualTimeMs > 5000
            || trail.first().tMs > mVisualTimeMs)) resetVisualState();
    const double dt = mVisualTimeMs < 0 ? 0 : double(now - mVisualTimeMs) / 1000;
    mVisualTimeMs = now;
    const bool windAvailable = !demo && WindManager::instance().available();
    mWind.observe(now, windAvailable, windAvailable ? WindManager::instance().windSpeed().value() : 0,
        windAvailable ? WindManager::instance().windDir().toRadians() : 0, 200);
    const bool windComp = windAvailable && ApplicationManager::instance().termalCenteringUiSettings.windCompensation();
    double &scale = demo ? mDemoMetersToPixels : mMetersToPixels;
    double distanceMax = 0;
    const qint64 window = qMin(qint64(30000),
        qint64(ApplicationManager::instance().termalCenteringUiSettings.pathLengthSeconds()) * 1000);
    for (int i = visibleStart(trail, now, window); i < trail.size(); ++i) {
        if (trail[i].tMs > now || trail[i].verticalSpeed < 0.1) continue;
        const Coord point = drifted(trail[i], now, windComp, mWind);
        distanceMax = qMax(distanceMax, double(center.distanceSphere(point).toMeters()) * scale);
    }
    // Preserve the old 0.005 ease at a nominal 200 ms, using source duration.
    if (distanceMax > height()/2 - 10) scale = qMax(0.2, scale - 0.025 * dt);
    if (distanceMax < height()/2 - 15) scale = qMin(1.0, scale + 0.025 * dt);
}

void TermalCentering::refreshSource()
{
    if (mDemo && mDemo->demoActive()) return;
    const auto &aircraft = AircraftManager::instance().aircraft;
    using F = FlightDataRouter::Field;
    if (!aircraft.flightProcessingAllowed() || !aircraft.available(F::Coordinate)
            || !aircraft.available(F::VerticalSpeed)) {
        resetVisualState(); update(); return;
    }
    if (mSourceRouter && mSourceGeneration != mSourceRouter->transitionToken().generation) {
        resetVisualState(); mCourseKnown = false;
        mSourceGeneration = mSourceRouter->transitionToken().generation;
    }
    // No course (slow or stopped): keep the last one instead of disappearing.
    if (aircraft.available(F::Course)) { mCourse = aircraft.course(); mCourseKnown = true; }
    if (!mCourseKnown) { update(); return; }
    observeVisuals(AircraftManager::instance().flightTrail.trail(), aircraft.coord(),
                   ThermalMap::instance().elapsedMs(), false);
    update();
}

void TermalCentering::refreshDemo()
{
    if (mDemo && mDemo->demoActive()) {
        const auto state = mDemo->snapshot();
        if (state.source.generation != mDemoGeneration) {
            resetVisualState(); mDemoGeneration = state.source.generation;
        }
        if (state.positionValid && state.courseValid && state.verticalSpeedValid) {
            Coord center; center.setLat(state.latitude); center.setLon(state.longitude);
            mCourse = Angle::fromDegrees(state.courseDegrees); mDemoGpsUtc = state.utcMs;
            observeVisuals(demoTrail(state), center, state.utcMs, true);
        } else resetVisualState();
    } else {
        // Demo over: mCourse may hold a demo course; the live view waits for a real one.
        resetVisualState();
        mCourseKnown = false;
    }
    update();
}

void TermalCentering::pushCourse(Angle course)
{
    mCourse = course;
    mCourseKnown = true;
    refreshSource();
}
