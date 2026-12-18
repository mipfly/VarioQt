#include "Compass.h"
#include <cmath>
#ifdef VARIOQT_DESKTOP_IGC
#include "Desktop/DesktopIgc.h"
#endif

#include <QPainter>
#include <QtMath>

#include "Utils/ChamferUtils.h"
#include "Utils/PixelStr.h"
#include "Utils/BoxColourScheme.h"
#include "Avionics/AircraftManager.h"
#include "Application/ApplicationManager.h"
#include "Avionics/WindManager.h"
#include "NavigationWaypoint/TaskManager.h"
#include "Hardware/MagnetometerManager.h"

namespace {
const double DriftMinKmh = 10.0;
const double DriftSmoothMs = 2000.0;
}

namespace {
bool validCoord(const Coord &c)
{
    return c.isValid()
        && std::isfinite(c.getLat().toDouble())
        && std::isfinite(c.getLon().toDouble())
        && std::abs(c.getLat().toDouble()) <= 90.0
        && std::abs(c.getLon().toDouble()) <= 180.0;
}

bool samePosition(const Coord &a, const Coord &b)
{
    return validCoord(a) && validCoord(b)
        && a.getLat().toDouble() == b.getLat().toDouble()
        && a.getLon().toDouble() == b.getLon().toDouble();
}

bool validBearingRadians(const Coord &from, const Coord &to, double &radians)
{
    if (!validCoord(from) || !validCoord(to) || samePosition(from, to))
        return false;
    radians = from.bearingTo(to);
    return std::isfinite(radians);
}

Coord activeRawTarget(Task &task)
{
    if (task.getNavToSpecial())
        return task.getSpecialTurnpoint().getWaypoint().coordonate();
    const auto points = task.getTurnPoints();
    const int index = task.getNavTargetIndex();
    if (index >= 0 && index < points.size())
        return points.at(index).getWaypoint().coordonate();
    return Coord();
}
}

Compass::Compass(UiElementDescriptor uiDescriptor, QWidget *parent) : BasicUiElement(parent)
{
    connect(&FlightDataRouter::instance(), &FlightDataRouter::sourceStateInvalidated,
            this, [this](quint64) {
                resetCachedIndicators();
                update();
            }, Qt::DirectConnection);
    connect(&FlightDataRouter::instance(), &FlightDataRouter::sourceResetRequired,
            this, [this](quint64) {
                resetCachedIndicators();
                update();
            }, Qt::DirectConnection);
    connect(&FlightDataRouter::instance(), &FlightDataRouter::sourceFieldUnavailable,
            this, [this](int) { update(); }, Qt::DirectConnection);

    mThermalDirectionRad = 0;
    mUiElementDescriptor = uiDescriptor;
    move(mUiElementDescriptor.possition);
    resize(uiDescriptor.with,mUiElementDescriptor.height);

    connect(&MagnetometerManager::instance(), &MagnetometerManager::headingChanged,
            this, [this] { update(); });
    connect(&AircraftManager::instance().aircraft,&Aircraft::courseChanged,
            this, &Compass::setCourse);
    connect(&AircraftManager::instance().aircraft,&Aircraft::coordChanged,
            this, [this](const Coord &) { update(); });
    connect(&AircraftManager::instance().aircraft,&Aircraft::primaryCompatibilityCommitted,
            this, [this](quint64) { update(); }, Qt::DirectConnection);

    connect(&TaskManager::instance().task, &Task::tasktp,
            this, [this] { update(); });

    connect(&AircraftManager::instance().lastLift,&LastLift::liftDir,
            this, &Compass::setThermalDir);

    connect(&WindManager::instance(),&WindManager::windSpeedComputeFinish,
            this, &Compass::setWindSpeed);

    connect(&WindManager::instance(),&WindManager::windDirComputeFinish,
            this, &Compass::setWindDir);
    connect(&WindManager::instance(),&WindManager::windInvalidated,
            this, [this] {
                mLiveWindDirectionAvailable = false;
                mWindDirectionStr = "---";
                mWindSpeedStr = "--";
                update();
            }, Qt::DirectConnection);

    mCourseStr = "--";
    mWindDirectionStr = "---";
    mWindSpeedStr = "--";

    const auto &aircraft = AircraftManager::instance().aircraft;
    if (aircraft.available(FlightDataRouter::Field::Course))
        setCourse(aircraft.course());
    if (WindManager::instance().available()) {
        setWindDir(WindManager::instance().windDir());
        setWindSpeed(WindManager::instance().windSpeed());
    }
#ifdef VARIOQT_DESKTOP_IGC
    connect(&AircraftManager::instance().aircraft, &Aircraft::primaryCompatibilityCommitted,
            this, [this](quint64) { refreshDesktopReplay(); }, Qt::DirectConnection);
    connect(&WindManager::instance(), &WindManager::windInvalidated,
            this, [this] { refreshDesktopReplay(); }, Qt::DirectConnection);
    connect(&FlightDataRouter::instance(), &FlightDataRouter::sourceStateInvalidated,
            this, [this](quint64) { refreshDesktopReplay(); }, Qt::DirectConnection);
    refreshDesktopReplay(); // A page may be constructed after observations arrived.
#endif
}

#ifdef VARIOQT_DESKTOP_IGC
bool Compass::desktopReplayContext() const {
    const auto &aircraft = AircraftManager::instance().aircraft;
    return DesktopIgc::requested()
        && FlightDataRouter::instance().transitionToken().origin == FlightSourceOrigin::Replay
        && aircraft.usingTypedCompatibility() && aircraft.flightProcessingAllowed();
}
void Compass::refreshDesktopReplay() {
    if (!DesktopIgc::requested()) return;
    mDesktopWaypointAvailable = mDesktopOptimizedAvailable = false;
    mDesktopLiftAvailable = mDesktopWindDirectionAvailable = false;
    mWindDirectionStr = "---"; mWindSpeedStr = "--";
    auto &manager = AircraftManager::instance(); auto &aircraft = manager.aircraft;
    using F = FlightDataRouter::Field;
    const bool ready = desktopReplayContext() && aircraft.available(F::Fix)
        && aircraft.available(F::Course) && aircraft.available(F::Coordinate);
    if (!ready) { mCourseStr = "--"; update(); return; }
    setCourse(aircraft.course()); // Original TRACK conversion and repaint path.
    auto &wind = WindManager::instance();
    if (wind.available()) {
        setWindSpeed(wind.windSpeed());
        mDesktopWindDirectionAvailable = wind.windSpeed().value() > 0;
        if (mDesktopWindDirectionAvailable) setWindDir(wind.windDir());
    }
    const auto own = aircraft.coord();
    double bearingRad = 0.0;
    if (manager.lastLift.available() && validBearingRadians(own, manager.lastLift.coordonate(), bearingRad)) {
        setThermalDir(Angle::fromRadians(bearingRad));
        mDesktopLiftAvailable = true;
    }
    auto &task = TaskManager::instance().task;
    const auto navigation = task.selectedNavigation(); // Qualified R2-E geometry, no task progress.
    if (navigation.available) {
        const Coord raw = activeRawTarget(task);
        if (validBearingRadians(own, raw, bearingRad)) {
            mWaypointDirection = Angle::fromRadians(bearingRad);
            mDesktopWaypointAvailable = true;
        }
        if (validCoord(navigation.target) && !samePosition(own, navigation.target)
                && std::isfinite(navigation.bearingRadians)) {
            mWaypointDirectionOptimised = Angle::fromRadians(navigation.bearingRadians);
            mDesktopOptimizedAvailable = true;
        }
    }
}
#endif
void Compass::resetCachedIndicators()
{
    mCourseValid = false;
    mLiveWaypointAvailable = false;
    mLiveOptimizedAvailable = false;
    mLiveLiftAvailable = false;
    mLiveWindDirectionAvailable = false;
    mHeadingRad = 0.0f;
    mHeadingDegrees = 0;
    mCourseStr = "--";
    mWindDirectionStr = "---";
    mWindSpeedStr = "--";
    mThermalDirectionRad = 0.0f;
}

void Compass::refreshLiveState()
{
    mLiveWaypointAvailable = false;
    mLiveOptimizedAvailable = false;
    mLiveLiftAvailable = false;
    mLiveWindDirectionAvailable = false;

    auto &manager = AircraftManager::instance();
    const auto &aircraft = manager.aircraft;
    using F = FlightDataRouter::Field;

    Angle course = aircraft.course();
    const bool courseAvail = aircraft.available(F::Course)
        && std::isfinite(course.toRadians()) && std::isfinite(course.toDegrees());
    if (courseAvail) {
        mCourseValid = true;
        mHeadingDegrees = static_cast<int>(course.toDegrees());
        mCourseStr = QString::number(course.toDegrees(), 'f', 0);
        mHeadingRad = course.toRadians();
    } else {
        // The GNSS drops the course whenever the glider stops moving: keep the
        // dial at the last heading instead of snapping it back to North, as
        // the compass always did. Only a source change or reset
        // (resetCachedIndicators) returns it to North.
        mCourseValid = false;
        mCourseStr = "--";
    }

    // Calibrated magnetometer: where north is relative to where the unit points
    const MagnetometerManager &mag = MagnetometerManager::instance();
    mMagHeading = mag.headingAvailable();
    if (mMagHeading)
        mMagHeadingRad = mag.trueHeadingDeg() * M_PI / 180.0;

    // Drift: where the glider goes (course) against where it points (heading).
    // Course from the GNSS is noise when crawling, so only from 10 km/h.
    mDriftValid = false;
    if (mMagHeading && courseAvail && aircraft.available(F::GroundSpeed)
            && aircraft.speed().toKilometersPerHour() >= DriftMinKmh) {
        const double raw = std::remainder(course.toDegrees() - mag.trueHeadingDeg(), 360.0);
        const qint64 dt = mDriftClock.isValid() ? mDriftClock.restart() : -1;
        if (!mDriftClock.isValid()) mDriftClock.start();
        if (!mDriftHave || dt < 0 || dt > 5000) {
            mDriftDeg = raw;
        } else {
            const double a = 1.0 - std::exp(-double(dt) / DriftSmoothMs);
            mDriftDeg = std::remainder(mDriftDeg + a * std::remainder(raw - mDriftDeg, 360.0), 360.0);
        }
        mDriftHave = true;
        mDriftValid = true;
    } else {
        mDriftHave = false;
    }

    auto &wind = WindManager::instance();
    if (dialValid() && wind.available() && std::isfinite(wind.windSpeed().value()) && wind.windSpeed().value() >= 0) {
        setWindSpeed(wind.windSpeed());
        Angle windDir = wind.windDir();
        if (wind.windSpeed().value() > 0 && std::isfinite(windDir.toRadians()) && std::isfinite(windDir.toDegrees())) {
            setWindDir(windDir);
            mLiveWindDirectionAvailable = true;
        } else {
            mWindDirectionStr = "---";
        }
    } else {
        mWindDirectionStr = "---";
        mWindSpeedStr = "--";
    }

    const Coord own = aircraft.coord();
    const bool posAvail = aircraft.available(F::Coordinate) && validCoord(own);
    if (!dialValid() || !posAvail) {
        mThermalDirectionRad = 0.0f;
        return;
    }

    double bearingRad = 0.0;
    if (manager.lastLift.available() && validBearingRadians(own, manager.lastLift.coordonate(), bearingRad)) {
        mThermalDirectionRad = bearingRad;
        mLiveLiftAvailable = true;
    } else {
        mThermalDirectionRad = 0.0f;
    }

    auto &task = TaskManager::instance().task;
    if (task.navigationAvailable()) {
        const Coord raw = activeRawTarget(task);
        if (validBearingRadians(own, raw, bearingRad)) {
            mWaypointDirection = Angle::fromRadians(bearingRad);
            mLiveWaypointAvailable = true;
        }
        if (mLiveWaypointAvailable && (task.getNavToSpecial() || samePosition(own, task.getCenter()))) {
            const Coord opt = task.getNextNavTarget();
            if (validBearingRadians(own, opt, bearingRad)) {
                mWaypointDirectionOptimised = Angle::fromRadians(bearingRad);
                mLiveOptimizedAvailable = true;
            }
        }
    }
}

bool Compass::waypointAvailable(bool optimized) const {
#ifdef VARIOQT_DESKTOP_IGC
    if (DesktopIgc::requested()) return desktopReplayContext()
        && (optimized ? mDesktopOptimizedAvailable : mDesktopWaypointAvailable);
#endif
    return dialValid() && (optimized ? mLiveOptimizedAvailable : mLiveWaypointAvailable);
}
bool Compass::liftAvailable() const {
#ifdef VARIOQT_DESKTOP_IGC
    if (DesktopIgc::requested()) return desktopReplayContext() && mDesktopLiftAvailable;
#endif
    return dialValid() && mLiveLiftAvailable;
}
bool Compass::windDirectionAvailable() const {
#ifdef VARIOQT_DESKTOP_IGC
    if (DesktopIgc::requested()) return desktopReplayContext() && mDesktopWindDirectionAvailable;
#endif
    return dialValid() && mLiveWindDirectionAvailable;
}

void Compass::resizeEvent(QResizeEvent *event) {
    Q_UNUSED( event )
    int _hgt = height();
    int _wdt = width();

    if (_wdt < 80) _wdt = 80;
    if (_wdt > 240) _wdt = 240;

    /*Should always be square*/
    if (_hgt != _wdt) {
        _hgt = _wdt;
    }

    if ((_hgt != height()) || (_wdt != width())) resize(_wdt, _hgt);

    int sizeStep = _wdt - _wdt % 10;

    _h1 = 20;
    _h2 = 7;
    _h3 = 18;
    _wd = 16;

    switch (sizeStep) {
    case 80:
        mFontSizeSmallText = 14;
        mFontSizeLargeText = 15;
        mCircleSpacing = 12;
        break;
    case 90:
        mFontSizeSmallText = 14;
        mFontSizeLargeText = 15;
        mCircleSpacing = 15;
        break;
    case 100:
        mFontSizeSmallText = 15;
        mFontSizeLargeText = 19;
        mCircleSpacing = 17;
        break;
    case 110:
        mFontSizeSmallText = 15;
        mFontSizeLargeText = 19;
        mCircleSpacing = 20;
        break;
    case 120:
        mFontSizeSmallText = 16;
        mFontSizeLargeText = 22;
        mCircleSpacing = 20;
        break;
    case 130:
        mFontSizeSmallText = 16;
        mFontSizeLargeText = 22;
        mCircleSpacing = 20;
        break;
    case 140:
        mFontSizeSmallText = 16;
        mFontSizeLargeText = 22;
        mCircleSpacing = 20;
        break;
    case 150:
        mFontSizeSmallText = 18;
        mFontSizeLargeText = 24;
        mCircleSpacing = 20;
        break;
    case 160:
        mFontSizeSmallText = 18;
        mFontSizeLargeText = 24;
        mCircleSpacing = 20;
        break;
    default:
        mFontSizeSmallText = 18;
        mFontSizeLargeText = 24;
        mCircleSpacing = 20;
        break;
    case 180:
        mFontSizeSmallText = 19;
        mFontSizeLargeText = 29;
        mCircleSpacing = 20;
        break;
    case 190:
        mFontSizeSmallText = 19;
        mFontSizeLargeText = 29;
        mCircleSpacing = 20;
        break;
    case 200:
        mFontSizeSmallText = 19;
        mFontSizeLargeText = 29;
        mCircleSpacing = 20;
        break;
    case 210:
        mFontSizeSmallText = 19;
        mFontSizeLargeText = 32;
        mCircleSpacing = 20;
        break;
    case 220:
        mFontSizeSmallText = 19;
        mFontSizeLargeText = 32;
        mCircleSpacing = 20;
        break;
    case 230:
        mFontSizeSmallText = 19;
        mFontSizeLargeText = 34;
        mCircleSpacing = 20;
        break;
    case 240:
        mFontSizeSmallText = 19;
        mFontSizeLargeText = 34;
        mCircleSpacing = 20;
        break;
    }
}

void Compass::setWindSpeed(Speed speed) {
    const double val = speed.value();
    if (!std::isfinite(val) || val < 0) {
        mWindSpeedStr = "--";
        return;
    }
    if(mUiElementDescriptor.unit == "knots") {
        mWindSpeedStr = QString::number(speed.toKnots(),'f',0);
    } else if(mUiElementDescriptor.unit == "mi/h") {
        mWindSpeedStr = QString::number(speed.toMilesPerHour(),'f',0);
    } else {
        mWindSpeedStr = QString::number(speed.toKilometersPerHour(),'f',0);
    }
}

void Compass::setCourse(Angle course) {
    const double rad = course.toRadians();
    const double deg = course.toDegrees();
    if (!std::isfinite(rad) || !std::isfinite(deg)) {
        // No usable course: keep the dial at the last heading (see refreshLiveState).
        mCourseValid = false;
        mCourseStr = "--";
        update();
        return;
    }
    mCourseValid = true;
    mHeadingDegrees = (int)deg;
    mCourseStr = QString::number(deg,'f',0);
    mHeadingRad = rad;
    update();
}

void Compass::setWindDir(Angle dir) {
    const double rad = dir.toRadians();
    const double deg = dir.toDegrees();
    if (!std::isfinite(rad) || !std::isfinite(deg)) {
        mWindDirectionStr = "---";
        return;
    }
    mWindDegrees = deg;
    mWindDirectionStr = QString::number(deg,'f',0);
    mWindDirectionRad = rad;
}

void Compass::setThermalDir(Angle dir) {
    const double rad = dir.toRadians();
    if (std::isfinite(rad)) {
        mThermalDirectionRad = rad;
    }
}

void Compass::paintEvent(QPaintEvent *event) {
    const Aircraft &sourceAircraft = AircraftManager::instance().aircraft;
    const bool recorded =
#ifdef VARIOQT_DESKTOP_IGC
        desktopReplayContext();
    if (DesktopIgc::requested() && !recorded) {
        QPainter unavailable(this); PixelStr::drawCentered(rect(), "--", unavailable); return;
    }
#else
        false;
#endif
    if (sourceAircraft.usingTypedCompatibility() && !recorded) {
        QPainter unavailable(this); PixelStr::drawCentered(rect(), "--", unavailable); return;
    }
    if (!recorded) {
        refreshLiveState();
    }
    Q_UNUSED( event )

    QPainter painter(this);

    const QVector<LocalChamfer> lc =
        ChamferUtils::computeLocalChamfers(pos().x(), pos().y(), width(), height(),
                                           ApplicationManager::instance().landscapeMode());
    if (!lc.isEmpty())
        ChamferUtils::applyClipPath(painter, width(), height(), lc);

    // Shift the compass centre down by the TR chamfer height so the circle
    // and wind-speed label clear the top-right cut corner.
    int mTop = 0;
    for (const LocalChamfer &ch : lc)
        if (ch.corner == LocalChamfer::TR) { mTop = ch.sideY; break; }

    _xc = ((width() - mRight) / 2) + (mRight / 2);
    _yc = (height() - mBottom - mTop) / 2 + mTop + 2;
    _r1 = (width() - mRight) / 2 - 1;
    _r2 = _r1 - mCircleSpacing;

    drawCircles(painter);
    drawLetters(painter, lc);
    drawArrow(painter);
    drawTaskArrow(painter);
    drawNorthArrow(painter);
    drawDrift(painter);
}

/* Drift on the course-up dial: a thick arc on the outer ring from the top
   (where the glider goes) to a tick where it points (heading). The arc opens
   towards the side the wind comes from: nose left of the track = wind from
   the left. Pointing into the wind, it closes. */
void Compass::drawDrift(QPainter &painter) {
    if (!mDriftValid) return;
    const QColor color = indicatorColor(mUiElementDescriptor.windColor);
    const double r = _r1 - 3;
    const QRectF ring(_xc - r, _yc - r, 2 * r, 2 * r);
    const QPen savedPen = painter.pen();
    painter.setBrush(Qt::NoBrush);
    if (std::fabs(mDriftDeg) >= 1.0) {
        painter.setPen(QPen(QBrush(color), 5, Qt::SolidLine, Qt::FlatCap));
        // Qt: 1/16 deg, counter-clockwise from 3 o'clock; drift > 0 = nose left
        painter.drawArc(ring, 90 * 16, int(std::lround(mDriftDeg * 16)));
    }
    // Heading tick across the ring
    const double a = M_PI_2 + mDriftDeg * M_PI / 180.0;
    painter.setPen(QPen(QBrush(color), 3, Qt::SolidLine, Qt::FlatCap));
    painter.drawLine(QPointF(_xc + (_r2 - 2) * qCos(a), _yc - (_r2 - 2) * qSin(a)),
                     QPointF(_xc + (_r1 + 1) * qCos(a), _yc - (_r1 + 1) * qSin(a)));
    painter.setPen(savedPen);
}

/* North from the magnetometer: a small filled triangle inside the inner
   circle, its tip on the circle, and a hollow one opposite (south). The dial stays course-up, so the angle between this and
   the dial's N is the drift: zero flying straight into still air, large in a
   strong crosswind, opposite when the wind blows the glider backwards. */
void Compass::drawNorthArrow(QPainter &painter) {
    if (!mMagHeading) return;
    // Seen from the unit, north is at -heading; drawn like the dial's letters.
    // Filled towards north, hollow towards south, like a compass needle.
    const double tip = _r2 - 1, base = _r2 - 13, half = 6;
    painter.setPen(QPen(QBrush("black"), 1));
    for (int end = 0; end < 2; ++end) {
        const double a = mMagHeadingRad + M_PI_2 + end * M_PI;
        const double c = qCos(a), s = qSin(a);
        const QPointF pts[3] = {
            QPointF(_xc + tip * c, _yc - tip * s),
            QPointF(_xc + base * c - half * s, _yc - base * s - half * c),
            QPointF(_xc + base * c + half * s, _yc - base * s + half * c),
        };
        painter.setBrush(end == 0 ? QBrush(Qt::black) : QBrush(Qt::white));
        painter.drawPolygon(pts, 3);
    }
    painter.setBrush(Qt::NoBrush);
}

void Compass::drawCircles(QPainter &painter) {
    painter.setPen(QPen(QBrush("black"),2));
    painter.drawEllipse(_xc - _r1, _yc - _r1, 2 * _r1 - 1, 2 * _r1 - 1);
    painter.setPen(QPen(QBrush("black"),1));
    painter.drawEllipse(_xc - _r2, _yc - _r2, 2 * _r2 - 1, 2 * _r2 - 1);
    painter.setPen(QPen(QBrush("black"),3));
    painter.drawLine(_xc, _yc-_r2,_xc, _yc-_r2-4);
    painter.setPen(QPen(QBrush("black"),1));
}

void Compass::drawLetters(QPainter &painter, const QVector<LocalChamfer> &lc) {
    const int W = width(), H = height();
    const int fL = mFontSizeLargeText;

    // Bottom-left: nudge each line independently — BL diagonal is steeper near y=H
    int blX_top = lc.isEmpty() ? 0 : ChamferUtils::minLeftX(lc, H - fL * 2, fL, H);
    int blX_bot = lc.isEmpty() ? 0 : ChamferUtils::minLeftX(lc, H - fL,     fL, H);
    PixelStr::drawStr(blX_top, H - fL * 2, "H",       fL, painter, Qt::AlignLeft);
    PixelStr::drawStr(blX_bot, H - fL,     mCourseStr, fL, painter, Qt::AlignLeft);

    // Bottom-right: one block for both lines
    int brX = lc.isEmpty() ? W : qMin(W, ChamferUtils::maxRightX(lc, H - fL * 2, fL * 2, W, H));
    PixelStr::drawStr(brX, H - fL * 2, "W",              fL, painter, Qt::AlignRight);
    PixelStr::drawStr(brX, H - fL,     mWindDirectionStr, fL, painter, Qt::AlignRight);

    // Top-right: wind speed
    int trX = lc.isEmpty() ? W : qMin(W, ChamferUtils::maxRightX(lc, 0, fL, W, H));
    PixelStr::drawStr(trX, 0, mWindSpeedStr, fL, painter, Qt::AlignRight);

    qreal r = qreal((_r1 + _r2) / 2);

    //_thermalDir = M_PI;

    int xE = _xc + int(r * qCos(mHeadingRad));
    int yE = _yc - int(r * qSin(mHeadingRad));

    int xN = _xc + int(r * qCos(mHeadingRad + M_PI_2));
    int yN = _yc - int(r * qSin(mHeadingRad + M_PI_2));

    int xW = _xc + int(r * qCos(mHeadingRad + M_PI));
    int yW = _yc - int(r * qSin(mHeadingRad + M_PI));

    int xS = _xc + int(r * qCos(mHeadingRad + 3 * M_PI_2));
    int yS = _yc - int(r * qSin(mHeadingRad + 3 * M_PI_2));

    int xT = _xc + int(r * qCos(mHeadingRad - mThermalDirectionRad + M_PI_2));
    int yT = _yc - int(r * qSin(mHeadingRad - mThermalDirectionRad + M_PI_2));

    int xWp = _xc + int((r-12) * qCos(mHeadingRad - mWaypointDirection.toRadians() + M_PI_2));
    int yWp = _yc - int((r-12) * qSin(mHeadingRad - mWaypointDirection.toRadians() + M_PI_2));

    PixelStr::drawStr(xE, yE-8, "E", mFontSizeSmallText, painter,Qt::AlignHCenter);
    PixelStr::drawStr(xN, yN-8, "N", mFontSizeSmallText, painter,Qt::AlignHCenter);
    PixelStr::drawStr(xW, yW-8, "W", mFontSizeSmallText, painter,Qt::AlignHCenter);
    PixelStr::drawStr(xS, yS-8, "S", mFontSizeSmallText, painter,Qt::AlignHCenter);

    if (liftAvailable()) {
        const QPen savedPen = painter.pen();
        painter.setPen(QPen(indicatorColor(mUiElementDescriptor.thermalColor)));
        PixelStr::drawStr(xT, yT-8, "T", mFontSizeSmallText, painter,Qt::AlignHCenter);
        painter.setPen(savedPen);
    }

    if (waypointAvailable()) {
        const QColor wpColor = indicatorColor(mUiElementDescriptor.waypointColor);
        const QPen savedPen = painter.pen();
        painter.setPen(QPen(wpColor));
        painter.setBrush(wpColor);
        painter.drawEllipse(xWp-4,yWp-4,8,8);
        painter.setPen(savedPen);
        painter.setBrush(Qt::transparent);
    }
}

QColor Compass::indicatorColor(UiElementDescriptor::BoxColour color) const
{
    return BoxColours::resolveIndicatorColor(color, mUiElementDescriptor.colourPanel,
                                             mUiElementDescriptor.colorMode);
}

void Compass::drawArrow(QPainter &painter) {
    if (!windDirectionAvailable()) return;
    int h1 = 20, h2 = 7 ,h3 = 18, wd = 16;
    QPoint arrPts[] { {_xc, _yc-h1}, {_xc-wd, _yc+h3}, {_xc, _yc+h2}, {_xc+wd, _yc+h3} };
    float angle = mWindDirectionRad - mHeadingRad + M_PI;
    //angle = M_PI/2;

    for  (QPoint &pt : arrPts) {
        qreal oldX = qreal(pt.x() - _xc);
        qreal oldY = qreal(pt.y() - _yc);

        int x = -int(oldX * qCos(angle) + oldY * qSin(angle));
        int y = int(oldY * qCos(angle) - oldX * qSin(angle));

        pt.setX(x + _xc);
        pt.setY(y + _yc);
    }
    painter.setPen(QPen(QBrush(indicatorColor(mUiElementDescriptor.windColor)),2));
    painter.drawPolygon(arrPts, 4);
}

void Compass::drawTaskArrow(QPainter &painter)
{
    if (!waypointAvailable(true)) return;
    int h1 = -30, h3 = +20, wd = 10;

    /* Make some scaling */
    h1 = h1 - (_r2-40);
    h3 = h3 + (_r2-40);

    QPoint arrPts[] { {_xc, _yc+h1}, {_xc+wd, _yc-h3},{_xc, _yc+h1}, {_xc-wd, _yc-h3} };

    float angle = mHeadingRad - mWaypointDirectionOptimised.toRadians();

    for  (QPoint &pt : arrPts) {

        qreal oldX = qreal(pt.x() - _xc);
        qreal oldY = qreal(pt.y() - _yc);

        int x = int(oldX * qCos(angle) + oldY * qSin(angle));
        int y = int(oldY * qCos(angle) - oldX * qSin(angle));

        pt.setX(x + _xc);
        pt.setY(y + _yc);

    }

    painter.setPen(QPen(QBrush(indicatorColor(mUiElementDescriptor.optimizedColor)),2));

    painter.drawLine(arrPts[0],arrPts[1]);
    painter.drawLine(arrPts[2],arrPts[3]);
}
