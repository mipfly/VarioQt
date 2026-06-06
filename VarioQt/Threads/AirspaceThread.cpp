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

#include "AirspaceThread.h"
#include "Airspace/OpenAirParser.h"
#include <QDebug>
#include "Application/VarioQSettings.h"
#include "Sound/SoundManager.h"
#include <cmath>

AirSpaceThread::AirSpaceThread()
{
    VarioQSettings settings;

    double lat = settings.value("AircraftManager/LastLat", 42.21).toDouble();
    double lon = settings.value("AircraftManager/LastLon", 21.42).toDouble();
    mapCenter.setLat(lat);
    mapCenter.setLon(lon);

    pathNear.setFillRule(Qt::WindingFill);
    pathVeryNear.setFillRule(Qt::WindingFill);
    pathDrawDistance.setFillRule(Qt::WindingFill);

    near                = settings.value("horisontalNear",       500).toFloat();
    veryNear            = settings.value("horisontalVeryNear",   250).toFloat();
    verticalWarningMeters = settings.value("verticalNear",       100).toFloat();
    drawHLimit          = settings.value("ignoreAirspaceOver",  5000).toFloat();
    airspaceFrontUp     = settings.value("navigation/airspaceFrontUp", false).toBool();
}

AirSpaceThread::~AirSpaceThread()
{
    VarioQSettings settings;
    settings.setValue("horisontalNear",           near);
    settings.setValue("horisontalVeryNear",        veryNear);
    settings.setValue("verticalNear",              verticalWarningMeters);
    settings.setValue("ignoreAirspaceOver",        drawHLimit);
    settings.setValue("navigation/airspaceFrontUp",airspaceFrontUp);
}

void AirSpaceThread::setCenter(Coord coord)
{
    if (accessible.tryLock()) {
        mapCenter = coord;
        accessible.unlock();
    }
}

void AirSpaceThread::setAltitude(Height h)
{
    if (accessible.tryLock()) {
        altitudeMeters = h.toMeters();
        accessible.unlock();
    }
}

void AirSpaceThread::run()
{
    QThread::sleep(10);
    while (!done) {
        accessible.lock();
        process();
        accessible.unlock();
        QThread::sleep(10);
    }
}

bool AirSpaceThread::getAirspaceFrontUp() const  { return airspaceFrontUp; }
void AirSpaceThread::setAirspaceFrontUp(bool v)   { airspaceFrontUp = v; }

float AirSpaceThread::getDrawHLimit() const        { return drawHLimit; }
void  AirSpaceThread::setDrawHLimit(float v)        { drawHLimit = v; }

float AirSpaceThread::getVerticalWarningMeters() const { return verticalWarningMeters; }
void  AirSpaceThread::setVerticalWarningMeters(float v) { verticalWarningMeters = v; }

float AirSpaceThread::getVeryNear() const          { return veryNear; }
void  AirSpaceThread::setVeryNear(float v)          { veryNear = v; }

float AirSpaceThread::getNear() const              { return near; }
void  AirSpaceThread::setNear(float v)              { near = v; }

void AirSpaceThread::reset()
{
    delete _p;
    _p = nullptr;
}

// ──────────────────────────────────────────────────────────────────────────────
// process() — called every 10 s while holding accessible
// ──────────────────────────────────────────────────────────────────────────────

void AirSpaceThread::process()
{
    VarioQSettings settings;

    bool drawAssert = false;

    if (_p == nullptr) {
        QStringList selected = settings.value("navigation/Airspaces").toStringList();
        if (selected.isEmpty()) return;

        _p = new OpenAirParser(selected);
        drawAssert = true;

        int err = _p->parse();
        if (err != 0) {
            qWarning() << "OAP: parse error at line" << err;
            delete _p;
            _p = nullptr;
            return;
        }
        qDebug() << "OAP: loaded" << _p->airSpaceUnits.count() << "airspaces";
    }

    drawDistance = 150000;

    // Rebuild the proximity circles in metre-space (1 pixel = 1 metre here).
    pathNear         = QPainterPath();
    pathVeryNear     = QPainterPath();
    pathDrawDistance = QPainterPath();
    pathNear.setFillRule(Qt::WindingFill);
    pathVeryNear.setFillRule(Qt::WindingFill);
    pathDrawDistance.setFillRule(Qt::WindingFill);
    pathNear.addEllipse(-near/2,         -near/2,         near,         near);
    pathVeryNear.addEllipse(-veryNear/2, -veryNear/2,     veryNear,     veryNear);
    pathDrawDistance.addEllipse(-drawDistance/2.0, -drawDistance/2.0,
                                drawDistance, drawDistance);

    // Trigger full drawable re-evaluation if moved more than 5 km.
    if (mapCenter.distanceSphere(drawableAssert).toKiloMeters() > 5) {
        drawableAssert = mapCenter;
        drawAssert     = true;
    }

    violationLevel = AirSpaceDistanceType::OK;

    for (int i = 0; i < _p->airSpaceUnits.count(); i++) {
        if (!_p->airSpaceUnits[i].isDrawable() && !drawAssert)
            continue;

        for (const AirSpacePrimitive &prim : _p->airSpaceUnits[i].aPrimitives) {
            QPainterPath local;
            local.setFillRule(Qt::WindingFill);

            if (prim.type == CIRCLE) {
                double dm  = mapCenter.distanceSphere(prim.x).toMeters();
                double ang = mapCenter.bearingTo(prim.x);
                double r   = prim.radiusMeters;
                local.addEllipse(dm*sin(ang) - r, dm*cos(ang)*-1 - r, r*2, r*2);
            } else if (prim.type == POLY) {
                QPolygonF poly;
                for (const Coord &c : prim.point) {
                    double dm  = mapCenter.distanceSphere(c).toMeters();
                    double ang = mapCenter.bearingTo(c);
                    poly.append(QPointF(dm*sin(ang), dm*cos(ang)*-1));
                }
                local.addPolygon(poly);
            } else {
                continue;
            }

            assessConflicts(i, local, drawAssert);
        }
    }

    // ── Play warning sounds ──────────────────────────────────────────────────
    // Sounds replay after kSoundCooldownCycles quiet cycles to avoid
    // drowning the pilot if they linger near / inside airspace.
    bool shouldAlert = (soundCooldown <= 0);

    if (violationLevel != AirSpaceDistanceType::OK) {
        if (shouldAlert) {
            switch (violationLevel) {
            case AirSpaceDistanceType::NEAR:
                SoundManager::instance().playFile("airspaceNear.wav");
                break;
            case AirSpaceDistanceType::VERYNEAR:
                SoundManager::instance().playFile("airspaceVeryNear.wav");
                break;
            case AirSpaceDistanceType::VIOLATED:
                SoundManager::instance().playFile("airspaceViolated.wav");
                break;
            default: break;
            }
            soundCooldown = kSoundCooldownCycles;
        } else {
            soundCooldown--;
        }
    } else {
        soundCooldown = 0;
    }
}

// ──────────────────────────────────────────────────────────────────────────────
// assessConflicts — horizontal + vertical proximity check
// ──────────────────────────────────────────────────────────────────────────────

void AirSpaceThread::assessConflicts(int idx, const QPainterPath &local, bool drawAssert)
{
    Q_UNUSED(drawAssert)

    AirSpace &as = _p->airSpaceUnits[idx];

    // ── Horizontal proximity ─────────────────────────────────────────────────
    AirSpaceDistanceType hDist = AirSpaceDistanceType::OK;

    if (pathDrawDistance.intersects(local)) {
        as.setDrawable(true);

        if (pathNear.intersects(local)) {
            hDist = AirSpaceDistanceType::NEAR;

            if (pathVeryNear.intersects(local)) {
                hDist = AirSpaceDistanceType::VERYNEAR;

                if (local.contains(QPoint(0, 0)))
                    hDist = AirSpaceDistanceType::VIOLATED;
            }
        }
    } else {
        as.setDrawable(false);
    }

    // ── Vertical proximity (only matters when horizontally close) ────────────
    AirSpaceDistanceType vDist = AirSpaceDistanceType::OK;

    if (hDist != AirSpaceDistanceType::OK) {
        double hi  = as.getAHiMeters();
        double lo  = as.getALowMeters();
        double alt = static_cast<double>(altitudeMeters);

        // Within vertical warning band
        if (alt - verticalWarningMeters < hi && alt + verticalWarningMeters > lo)
            vDist = AirSpaceDistanceType::VERYNEAR;

        // Actually inside the vertical band
        if (alt < hi && alt > lo)
            vDist = AirSpaceDistanceType::VIOLATED;
    }

    // ── Combine horizontal + vertical into final violation level ─────────────
    AirSpaceDistanceType violation = AirSpaceDistanceType::OK;

    if (hDist == AirSpaceDistanceType::VIOLATED && vDist == AirSpaceDistanceType::VIOLATED) {
        violation = AirSpaceDistanceType::VIOLATED;
    } else if (hDist == AirSpaceDistanceType::VIOLATED && vDist == AirSpaceDistanceType::VERYNEAR) {
        violation = AirSpaceDistanceType::VERYNEAR;
    } else if (hDist == AirSpaceDistanceType::VERYNEAR && vDist != AirSpaceDistanceType::OK) {
        violation = AirSpaceDistanceType::VERYNEAR;
    } else if (hDist == AirSpaceDistanceType::NEAR && vDist != AirSpaceDistanceType::OK) {
        violation = AirSpaceDistanceType::NEAR;
    }

    // Update the stored distance for this airspace (used by the plot widget).
    as.setDistance(violation);

    // Always propagate to the global violation level — even if the distance
    // hasn't changed since last cycle, so sustained incursions keep alerting.
    if (violation > violationLevel)
        violationLevel = violation;
}
