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

    mIgnoreClassE = settings.value("navigation/ignoreClassE", false).toBool();
    mIgnoreClassF = settings.value("navigation/ignoreClassF", false).toBool();
    mIgnoreClassG = settings.value("navigation/ignoreClassG", false).toBool();
    mIgnoreTmz    = settings.value("navigation/ignoreTmz",    false).toBool();
    mIgnoredKeys  = settings.value("navigation/ignoredAirspaces").toStringList();
}

// Ignore entries are keyed by file + name (names are not unique across files).
static QString igKey(const QString &file, const QString &name)
{
    return file + QChar(0x1f) + name;
}

// Same reasoning as Glider::saveSettings(): written on the way out, which a
// killed process never reaches.
void AirSpaceThread::saveSettings()
{
    VarioQSettings settings;
    settings.setValue("horisontalNear",           near);
    settings.setValue("horisontalVeryNear",        veryNear);
    settings.setValue("verticalNear",              verticalWarningMeters);
    settings.setValue("ignoreAirspaceOver",        drawHLimit);
    settings.setValue("navigation/airspaceFrontUp",airspaceFrontUp);
}

AirSpaceThread::~AirSpaceThread()
{
    saveSettings();
}

void AirSpaceThread::setCenter(Coord coord)
{
    const auto producer=FlightWarningToken::capture();
    if (accessible.tryLock()) {
        mCenterProducer=producer;
        mapCenter = coord;
        accessible.unlock();
    }
}

void AirSpaceThread::setAltitude(Height h)
{
    const auto producer=FlightWarningToken::capture();
    if (accessible.tryLock()) {
        mAltitudeProducer=producer;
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

bool AirSpaceThread::getIgnoreClass(AirSpaceClass c) const
{
    QMutexLocker lock(&mIgnoreMutex);
    switch (c) {
    case E: return mIgnoreClassE;
    case F: return mIgnoreClassF;
    case G: return mIgnoreClassG;
    case TMZ:
    case RMZ: return mIgnoreTmz;
    default: return false;
    }
}

void AirSpaceThread::setIgnoreClass(AirSpaceClass c, bool ignore)
{
    {
        QMutexLocker lock(&mIgnoreMutex);
        switch (c) {
        case E: mIgnoreClassE = ignore; break;
        case F: mIgnoreClassF = ignore; break;
        case G: mIgnoreClassG = ignore; break;
        case TMZ:
        case RMZ: mIgnoreTmz = ignore; break;
        default: return;
        }
        mForceDrawAssert = true;
    }
    VarioQSettings settings;
    settings.setValue("navigation/ignoreClassE", mIgnoreClassE);
    settings.setValue("navigation/ignoreClassF", mIgnoreClassF);
    settings.setValue("navigation/ignoreClassG", mIgnoreClassG);
    settings.setValue("navigation/ignoreTmz",    mIgnoreTmz);
}

void AirSpaceThread::ignoreAirspace(const QString &file, const QString &name)
{
    if (name.isEmpty())
        return;
    {
        QMutexLocker lock(&mIgnoreMutex);
        const QString k = igKey(file, name);
        if (mIgnoredKeys.contains(k))
            return;
        mIgnoredKeys.append(k);
        mForceDrawAssert = true;
    }
    VarioQSettings settings;
    settings.setValue("navigation/ignoredAirspaces", mIgnoredKeys);
}

void AirSpaceThread::unignoreAirspace(const QString &file, const QString &name)
{
    {
        QMutexLocker lock(&mIgnoreMutex);
        if (!mIgnoredKeys.removeOne(igKey(file, name)))
            return;
        // Force a full re-evaluation so the restored airspace is drawn and
        // assessed again on the next cycle.
        mForceDrawAssert = true;
    }
    VarioQSettings settings;
    settings.setValue("navigation/ignoredAirspaces", mIgnoredKeys);
}

bool AirSpaceThread::isIgnored(const QString &file, const QString &name) const
{
    QMutexLocker lock(&mIgnoreMutex);
    return mIgnoredKeys.contains(igKey(file, name));
}

QList<AirspaceViolation> AirSpaceThread::ignoredAirspaces() const
{
    QMutexLocker lock(&mIgnoreMutex);
    QList<AirspaceViolation> out;
    for (const QString &k : mIgnoredKeys) {
        const int sep = k.indexOf(QChar(0x1f));
        AirspaceViolation v;
        v.file = sep >= 0 ? k.left(sep)      : QString();
        v.name = sep >= 0 ? k.mid(sep + 1)   : k;
        out.append(v);
    }
    return out;
}

QList<AirspaceViolation> AirSpaceThread::allAirspaces()
{
    QList<AirspaceViolation> out;
    QMutexLocker lock(&accessible);   // held only briefly during process()
    if (!_p)
        return out;
    for (const AirSpace &as : _p->airSpaceUnits) {
        AirspaceViolation v;
        v.name = as.aName;
        v.file = as.aFile;
        v.description = OpenAirParser::airSpaceClassToString(as.aClass)
                      + "  " + as.aLowStr + " -> " + as.aHiStr;
        out.append(v);
    }
    return out;
}

void AirSpaceThread::clearIgnoredAirspaces()
{
    {
        QMutexLocker lock(&mIgnoreMutex);
        mIgnoredKeys.clear();
        mForceDrawAssert = true;
    }
    VarioQSettings settings;
    settings.setValue("navigation/ignoredAirspaces", QStringList());
}

QList<AirspaceViolation> AirSpaceThread::violatedAirspaces()
{
    QMutexLocker lock(&mIgnoreMutex);
    return mViolationProducer.current() ? mViolations : QList<AirspaceViolation>();
}

bool AirSpaceThread::isIgnored(const AirSpace &as) const
{
    QMutexLocker lock(&mIgnoreMutex);
    if (mIgnoreClassE && as.aClass == E) return true;
    if (mIgnoreClassF && as.aClass == F) return true;
    if (mIgnoreClassG && as.aClass == G) return true;
    if (mIgnoreTmz && (as.aClass == TMZ || as.aClass == RMZ)) return true;
    return mIgnoredKeys.contains(igKey(as.aFile, as.aName));
}

void AirSpaceThread::reset()
{
    delete _p;
    _p = nullptr;
}

// ──────────────────────────────────────────────────────────────────────────────
// process() — called every 10 s while holding accessible
// ──────────────────────────────────────────────────────────────────────────────

void AirSpaceThread::calculate()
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

    // ...or if the ignore settings just changed, so an un-ignored airspace is
    // re-evaluated (and drawn/warned) again rather than staying hidden until the
    // aircraft moves 5 km.
    {
        QMutexLocker lock(&mIgnoreMutex);
        if (mForceDrawAssert) {
            drawAssert       = true;
            mForceDrawAssert = false;
        }
    }

    violationLevel = AirSpaceDistanceType::OK;

    for (int i = 0; i < _p->airSpaceUnits.count(); i++) {
        // Ignored airspaces (by class E/F/G or by name) raise no warning and are
        // not drawn.
        if (isIgnored(_p->airSpaceUnits[i])) {
            _p->airSpaceUnits[i].setDistance(AirSpaceDistanceType::OK);
            _p->airSpaceUnits[i].setDrawable(false);
            continue;
        }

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

    // ── Publish the list of violated airspaces for the airspace menu ─────────
    {
        QList<AirspaceViolation> violations;
        for (const AirSpace &as : _p->airSpaceUnits) {
            if (as.getDistance() != AirSpaceDistanceType::VIOLATED)
                continue;
            AirspaceViolation v;
            v.name = as.aName;
            v.file = as.aFile;
            v.description = OpenAirParser::airSpaceClassToString(as.aClass)
                          + "  " + as.aLowStr + " -> " + as.aHiStr;
            violations.append(v);
        }
        QMutexLocker lock(&mIgnoreMutex);
        mViolations = violations;
        mViolationProducer=mWorkProducer;
    }

    // ── Play warning sounds ──────────────────────────────────────────────────
    // Sounds replay after kSoundCooldownCycles quiet cycles to avoid
    // drowning the pilot if they linger near / inside airspace.
    bool shouldAlert = (soundCooldown <= 0);

    if (mWorkProducer.current() && violationLevel != AirSpaceDistanceType::OK) {
        if (shouldAlert) {
            switch (violationLevel) {
            case AirSpaceDistanceType::NEAR:
                SoundManager::instance().playFlightFile("airspaceNear.wav",mWorkProducer);
                break;
            case AirSpaceDistanceType::VERYNEAR:
                SoundManager::instance().playFlightFile("airspaceVeryNear.wav",mWorkProducer);
                break;
            case AirSpaceDistanceType::VIOLATED:
                SoundManager::instance().playFlightFile("airspaceViolated.wav",mWorkProducer);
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

void AirSpaceThread::process() {
    // accessible serializes the existing input/parser geometry. The lightweight
    // work mutex lets an entry owner request retirement without waiting for it.
    {
        QMutexLocker lock(&mWorkMutex);
        if (mQuiescence.held) return;
        mWorkInFlight=true;
    }
    mWorkProducer=mCenterProducer;
    mWorkProducer.valid=mWorkProducer.valid && mAltitudeProducer.valid
        && mWorkProducer.generation==mAltitudeProducer.generation;
    calculate();
    {
        QMutexLocker lock(&mWorkMutex);
        mWorkInFlight=false; // all synchronous publications/callbacks returned
    }
}
bool AirSpaceThread::requestQuiescence(quint64 request) {
    QMutexLocker lock(&mWorkMutex);
    if (!request || request<mQuiescence.request) return false;
    const auto generation=FlightDataSession::instance().generation();
    if (request==mQuiescence.request)
        return mQuiescence.held && mQuiescence.generation==generation;
    mQuiescence.request=request; mQuiescence.generation=generation; mQuiescence.held=true;
    return true;
}
AirSpaceThread::Quiescence AirSpaceThread::quiescence() const {
    QMutexLocker lock(&mWorkMutex);
    auto q=mQuiescence; q.complete=q.held && !mWorkInFlight; return q;
}
bool AirSpaceThread::releaseQuiescence(quint64 request) {
    QMutexLocker lock(&mWorkMutex);
    if (!request || request!=mQuiescence.request || !mQuiescence.held || mWorkInFlight
            || mQuiescence.generation!=FlightDataSession::instance().generation()
            || !FlightDataSession::instance().allowsFlightSideEffects()) return false;
    mQuiescence.held=false; return true;
}
