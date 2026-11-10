#include "Compass.h"
#ifdef VARIOQT_DESKTOP_IGC
#include "Desktop/DesktopIgc.h"
#include <cmath>
#endif

#include <QPainter>
#include <QtMath>

#include "Utils/ChamferUtils.h"
#include "Utils/PixelStr.h"
#include "Avionics/AircraftManager.h"
#include "Application/ApplicationManager.h"
#include "Avionics/WindManager.h"
#include "NavigationWaypoint/TaskManager.h"

Compass::Compass(UiElementDescriptor uiDescriptor, QWidget *parent) : BasicUiElement(parent)
{
    connect(&FlightDataRouter::instance(), &FlightDataRouter::sourceStateInvalidated,
            this, [this](quint64) {
                mWindDirectionStr = "---"; mWindSpeedStr = "--"; mThermalDirectionRad = 0; update();
            }, Qt::DirectConnection);
    mThermalDirectionRad = 0;
    mUiElementDescriptor = uiDescriptor;
    move(mUiElementDescriptor.possition);
    resize(uiDescriptor.with,mUiElementDescriptor.height);

    connect(&AircraftManager::instance().aircraft,&Aircraft::courseChanged,
            this, &Compass::setCourse);

    connect(&AircraftManager::instance().lastLift,&LastLift::liftDir,
            this, &Compass::setThermalDir);

    connect(&WindManager::instance(),&WindManager::windSpeedComputeFinish,
            this, &Compass::setWindSpeed);

    connect(&WindManager::instance(),&WindManager::windDirComputeFinish,
            this, &Compass::setWindDir);

    mWindDirectionStr = "---";
    mWindSpeedStr = "--";

    setCourse(AircraftManager::instance().aircraft.course());
    setWindDir(WindManager::instance().windDir());
    setWindSpeed(WindManager::instance().windSpeed());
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
    const auto bearingAvailable = [&own](const Coord &target) {
        return target.isValid() && std::isfinite(target.getLat().toDouble())
            && std::isfinite(target.getLon().toDouble())
            && std::abs(target.getLat().toDouble()) <= 90 && std::abs(target.getLon().toDouble()) <= 180
            && (own.getLat().toDouble() != target.getLat().toDouble()
                || own.getLon().toDouble() != target.getLon().toDouble());
    };
    if (manager.lastLift.available() && bearingAvailable(manager.lastLift.coordonate())) {
        setThermalDir(Angle::fromRadians(own.bearingTo(manager.lastLift.coordonate())));
        mDesktopLiftAvailable = true;
    }
    auto &task = TaskManager::instance().task;
    const auto navigation = task.selectedNavigation(); // Qualified R2-E geometry, no task progress.
    if (navigation.available) {
        Coord raw;
        if (task.getNavToSpecial()) raw = task.getSpecialTurnpoint().getWaypoint().coordonate();
        else {
            const auto points = task.getTurnPoints(); const int index = task.getNavTargetIndex();
            if (index >= 0 && index < points.size()) raw = points.at(index).getWaypoint().coordonate();
        }
        if (bearingAvailable(raw)) {
            mWaypointDirection = Angle::fromRadians(task.getCourseToWp());
            mDesktopWaypointAvailable = true;
        }
        if (bearingAvailable(navigation.target)) {
            mWaypointDirectionOptimised = Angle::fromRadians(navigation.bearingRadians);
            mDesktopOptimizedAvailable = true;
        }
    }
}
#endif
bool Compass::waypointAvailable(bool optimized) const {
#ifdef VARIOQT_DESKTOP_IGC
    if (DesktopIgc::requested()) return desktopReplayContext()
        && (optimized ? mDesktopOptimizedAvailable : mDesktopWaypointAvailable);
#else
    Q_UNUSED(optimized)
#endif
    return !AircraftManager::instance().aircraft.sourceStateWasReset()
        || TaskManager::instance().task.navigationAvailable();
}
bool Compass::liftAvailable() const {
#ifdef VARIOQT_DESKTOP_IGC
    if (DesktopIgc::requested()) return desktopReplayContext() && mDesktopLiftAvailable;
#endif
    return !AircraftManager::instance().aircraft.sourceStateWasReset()
        || AircraftManager::instance().lastLift.available();
}
bool Compass::windDirectionAvailable() const {
#ifdef VARIOQT_DESKTOP_IGC
    if (DesktopIgc::requested()) return desktopReplayContext() && mDesktopWindDirectionAvailable;
#endif
    return !AircraftManager::instance().aircraft.sourceStateWasReset() || WindManager::instance().available();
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
    if(mUiElementDescriptor.unit == "knots") {
        mWindSpeedStr = QString::number(speed.toKnots(),'f',0);
    } else if(mUiElementDescriptor.unit == "mi/h") {
        mWindSpeedStr = QString::number(speed.toMilesPerHour(),'f',0);
    } else {
        mWindSpeedStr = QString::number(speed.toKilometersPerHour(),'f',0);
    }
}

void Compass::setCourse(Angle course) {
    mHeadingDegrees = (int)course.toDegrees();
    mCourseStr = QString::number(course.toDegrees(),'f',0);
    mHeadingRad = course.toRadians();
    update();
}

void Compass::setWindDir(Angle dir) {
    mWindDegrees = dir.toDegrees();
    mWindDirectionStr = QString::number(dir.toDegrees(),'f',0);
    mWindDirectionRad = dir.toRadians();
}

void Compass::setThermalDir(Angle dir) {
    mThermalDirectionRad = dir.toRadians();
}

void Compass::paintEvent(QPaintEvent *event) {
    const Aircraft &sourceAircraft = AircraftManager::instance().aircraft;
    const bool recorded =
#ifdef VARIOQT_DESKTOP_IGC
        desktopReplayContext();
    if (DesktopIgc::requested() && !recorded) {
        QPainter unavailable(this); unavailable.drawText(rect(), Qt::AlignCenter, "--"); return;
    }
#else
        false;
#endif
    if (sourceAircraft.usingTypedCompatibility() && !recorded) {
        QPainter unavailable(this); unavailable.drawText(rect(), Qt::AlignCenter, "--"); return;
    }
    if (sourceAircraft.sourceStateWasReset() &&
        (!sourceAircraft.available(FlightDataRouter::Field::Course) || !sourceAircraft.available(FlightDataRouter::Field::Coordinate))) {
        QPainter unavailable(this); unavailable.drawText(rect(), Qt::AlignCenter, "--"); return;
    }
    Q_UNUSED( event )
    if (!sourceAircraft.sourceStateWasReset() || TaskManager::instance().task.navigationAvailable()) {
        mWaypointDirection = Angle::fromRadians(TaskManager::instance().task.getCourseToWp());
        mWaypointDirectionOptimised = Angle::fromRadians(TaskManager::instance().task.getCourseToWpOptimised());
    }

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

    if (liftAvailable())
        PixelStr::drawStr(xT, yT-8, "T", mFontSizeSmallText, painter,Qt::AlignHCenter);

    painter.setBrush(Qt::black);
    if (waypointAvailable())
        painter.drawEllipse(xWp-4,yWp-4,8,8);
    painter.setBrush(Qt::transparent);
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
    painter.setPen(QPen(QBrush("black"),2));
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

    painter.setPen(QPen(QBrush("black"),2));

    painter.drawLine(arrPts[0],arrPts[1]);
    painter.drawLine(arrPts[2],arrPts[3]);
}
