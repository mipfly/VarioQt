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
#include "Nmea/NmeaParser.h"
#include "Sound/SoundManager.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

AirSpaceThread::AirSpaceThread(MonotonicNow now) : mWarningNow(std::move(now))
{
    mWarningClock.start();
    if (!mWarningNow)
        mWarningNow = [this] { return mWarningClock.elapsed(); };

    VarioQSettings settings;
    mSilentOnGround = settings.value("navigation/airspaceSilentOnGround", false).toBool();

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

bool AirSpaceThread::silentOnGround() const
{
    QMutexLocker lock(&mInputMutex);
    return mSilentOnGround;
}

void AirSpaceThread::setSilentOnGround(bool enabled)
{
    QMutexLocker lock(&mInputMutex);
    mSilentOnGround = enabled;
    VarioQSettings settings;
    settings.setValue("navigation/airspaceSilentOnGround", enabled);
}

void AirSpaceThread::initializeGroundEligibility(bool initialBoot)
{
    QMutexLocker lock(&mInputMutex);
    mGroundGeneration = FlightDataSession::instance().generation();
    mGroundPending = initialBoot;
    mGroundEstablished = false;
}

void AirSpaceThread::groundCandidateRevoked()
{
    QMutexLocker lock(&mInputMutex);
    mGroundPending = false;
    mGroundEstablished = false;
}

void AirSpaceThread::groundInputsLost()
{
    QMutexLocker lock(&mInputMutex);
    if (mGroundEstablished) {
        mGroundEstablished = false;
        mGroundPending = false;
    }
}

void AirSpaceThread::flightConfirmed()
{
    QMutexLocker lock(&mInputMutex);
    mGroundPending = false;
    mGroundEstablished = false;
    mGroundGeneration = FlightDataSession::instance().generation();
    mTakeoffRearm = mSilentOnGround;
}

void AirSpaceThread::automaticGroundConfirmed(bool qualified)
{
    QMutexLocker lock(&mInputMutex);
    mGroundGeneration = FlightDataSession::instance().generation();
    mGroundPending = qualified && mInputValidity && mInputValidity->current();
    mGroundEstablished = mGroundPending;
}

void AirSpaceThread::bindNavigation(FlightDataRouter &router, NmeaParser &parser)
{
    using F = FlightDataRouter::Field;
    Q_ASSERT(router.onOwnerThread() && thread() == router.thread() && parser.thread() == router.thread());
    connect(&router, &FlightDataRouter::fixCoordonateReceived, this,
            [this, &router, &parser](Coord position) {
        if (router.available(F::Fix) && router.available(F::Coordinate))
            acceptPosition(FlightWarningToken::capture(), &position, parser.navigationDeadline());
    }, Qt::DirectConnection);
    connect(&router, &FlightDataRouter::fixSignalGood, this,
            [this, &router, &parser](bool good) {
        if (good && router.available(F::Fix) && router.available(F::Coordinate))
            acceptPosition(FlightWarningToken::capture(), nullptr, parser.navigationDeadline());
    }, Qt::DirectConnection);
    connect(&router, &FlightDataRouter::varioMslHeightChanged, this, [this](Height altitude) {
        acceptAltitude(FlightWarningToken::capture(), altitude);
    }, Qt::DirectConnection);
    connect(&router, &FlightDataRouter::sourceFieldUnavailable, this, [this](int field) {
        if (field == int(F::Fix) || field == int(F::Coordinate))
            retirePosition();
        else if (field == int(F::BarometricAltitude))
            barometricLinkLost();
    }, Qt::DirectConnection);
    connect(&router, &FlightDataRouter::sourceResetRequired, this, &AirSpaceThread::resetNavigation,
            Qt::DirectConnection);
    connect(&router, &QObject::destroyed, this, &AirSpaceThread::resetNavigation,
            Qt::DirectConnection);
}

void AirSpaceThread::retireEvaluation()
{
    if (mGroundEstablished) {
        mGroundEstablished = false;
        mGroundPending = false;
    }
    if (mInputValidity)
        mInputValidity->deadlineNs.store(0);
    mInputValidity.reset();
    mEvaluation = Evaluation();
    mEvaluationProducer = FlightWarningToken();
}

void AirSpaceThread::prepareInput(FlightWarningToken source)
{
    if (!mInput.source.valid || mInput.source.generation != source.generation) {
        retireEvaluation();
        mInput = NavigationInput();
        mInput.source = source;
    }
    retireExpiredPosition();
}

void AirSpaceThread::retireExpiredPosition()
{
    if (mInput.positionAvailable && mInput.positionDeadline.hasExpired()) {
        retireEvaluation();
        mInput.positionAvailable = false;
        mInput.altitudeAvailable = false;
    }
}

void AirSpaceThread::refreshInputValidity()
{
    if (!mInput.positionAvailable || !mInput.altitudeAvailable)
        return;
    if (mInputValidity && !mInputValidity->current())
        retireEvaluation();
    if (!mInputValidity)
        mInputValidity = std::make_shared<FlightWarningToken::InputValidity>();
    mInputValidity->deadlineNs.store(mInput.positionDeadline.deadlineNSecs());
    if (mGroundPending && mGroundGeneration == mInput.source.generation)
        mGroundEstablished = true;
}

void AirSpaceThread::acceptPosition(FlightWarningToken source, const Coord *position, QDeadlineTimer deadline)
{
    QMutexLocker lock(&mInputMutex);
    if (!source.current())
        return;
    const bool hadEvaluation = mEvaluationProducer.valid;
    prepareInput(source);
    if (deadline.hasExpired()) {
        if (mInput.positionAvailable) {
            retireEvaluation();
            mInput.positionAvailable = false;
            mInput.altitudeAvailable = false;
        }
    } else {
        if (position) {
            mInput.position = *position;
            mInput.positionAvailable = true;
        }
        // RMC can renew the deadline of an existing eligible GGA. It cannot
        // restore a position after invalidation or expiry.
        mInput.positionDeadline = deadline;
        refreshInputValidity();
    }
    const bool retired = hadEvaluation && !mEvaluationProducer.valid;
    lock.unlock();
    if (retired)
        emit evaluationChanged();
}

void AirSpaceThread::acceptAltitude(FlightWarningToken source, Height altitude)
{
    QMutexLocker lock(&mInputMutex);
    if (!source.current())
        return;
    const bool hadEvaluation = mEvaluationProducer.valid;
    prepareInput(source);
    const double meters = altitude.toMeters();
    if (!std::isfinite(meters) || meters < std::numeric_limits<int>::min()
            || meters > std::numeric_limits<int>::max()) {
        retireEvaluation();
        mInput.altitudeAvailable = false;
    } else {
        mInput.altitudeMeters = static_cast<int>(meters);
        mInput.altitudeAvailable = true;
        refreshInputValidity();
    }
    const bool retired = hadEvaluation && !mEvaluationProducer.valid;
    lock.unlock();
    if (retired)
        emit evaluationChanged();
}

void AirSpaceThread::retirePosition()
{
    {
        QMutexLocker lock(&mInputMutex);
        retireEvaluation();
        if (mInput.positionAvailable)
            mInput.altitudeAvailable = false;
        mInput.positionAvailable = false;
    }
    emit evaluationChanged();
}

void AirSpaceThread::barometricLinkLost()
{
    {
        QMutexLocker lock(&mInputMutex);
        retireEvaluation();
        mInput.altitudeAvailable = false;
    }
    emit evaluationChanged();
}

void AirSpaceThread::resetNavigation()
{
    {
        QMutexLocker lock(&mInputMutex);
        retireEvaluation();
        mGroundPending = false;
        mTakeoffRearm = false;
        mInput = NavigationInput();
    }
    emit evaluationChanged();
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
    return evaluation().violations;
}

AirSpaceThread::Evaluation AirSpaceThread::evaluation() const
{
    QMutexLocker lock(&mInputMutex);
    return mEvaluationProducer.current() ? mEvaluation : Evaluation();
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
    {
        QMutexLocker lock(&accessible);
        delete _p;
        _p = nullptr;
        mWarningPolicy.reset();
        QMutexLocker inputLock(&mInputMutex);
        retireExpiredPosition();
        retireEvaluation();
        refreshInputValidity();
    }
    emit evaluationChanged();
}

// ──────────────────────────────────────────────────────────────────────────────
// process() — called every 10 s while holding accessible
// ──────────────────────────────────────────────────────────────────────────────

void AirSpaceThread::calculate(const NavigationInput &input, FlightWarningToken producer)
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

    AirspaceWarningPolicy::Conflicts conflicts;
    const bool evaluate = producer.current();

    for (int i = 0; i < _p->airSpaceUnits.count(); i++) {
        AirSpace &as = _p->airSpaceUnits[i];
        // Ignored airspaces (by class E/F/G or by name) raise no warning and are
        // not drawn.
        if (isIgnored(as)) {
            as.setDistance(OK);
            as.setDrawable(false);
            continue;
        }

        if (!as.isDrawable() && !drawAssert) {
            // An unavailable cycle can update drawability while leaving distance cached.
            if (evaluate)
                as.setDistance(OK);
            continue;
        }

        AirSpaceDistanceType severity = OK;
        for (const AirSpacePrimitive &prim : as.aPrimitives) {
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

            severity = std::max(severity, assessConflicts(i, local, evaluate));
        }
        if (severity != OK) {
            const QString key = igKey(as.aFile, as.aName);
            conflicts.insert(key, std::max(severity, conflicts.value(key, OK)));
        }
    }

    QList<AirspaceViolation> violations;
    if (evaluate) {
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
    }
    publishEvaluation(input, producer, std::move(conflicts), std::move(violations));
}

void AirSpaceThread::publishEvaluation(const NavigationInput &input, FlightWarningToken producer,
                                       AirspaceWarningPolicy::Conflicts conflicts,
                                       QList<AirspaceViolation> violations)
{
    AirSpaceDistanceType warning = OK;
    {
        QMutexLocker lock(&mInputMutex);
        if (!producer.current() || input.positionDeadline.hasExpired()) {
            mEvaluation = Evaluation();
            mEvaluationProducer = FlightWarningToken();
            mWarningPolicy.reset();
        } else {
            if (mEvaluationProducer.inputValidity != producer.inputValidity)
                mWarningPolicy.reset();
            mEvaluation.state = conflicts.isEmpty() ? Evaluation::State::Clear : Evaluation::State::Conflict;
            mEvaluation.violations = std::move(violations);
            mEvaluationProducer = producer;
            if (mGroundGeneration != producer.generation) {
                mGroundPending = false;
                mGroundEstablished = false;
                mTakeoffRearm = false;
            }
            if (mGroundPending) mGroundEstablished = true;
            if (mTakeoffRearm) {
                mWarningPolicy.reset();
                mTakeoffRearm = false;
            }
            warning = mWarningPolicy.evaluate(std::move(conflicts), producer, mWarningNow(),
                                             mSilentOnGround && mGroundEstablished);
        }
    }
    emit evaluationChanged();
    if (!producer.current())
        return;
    switch (warning) {
    case NEAR:
        SoundManager::instance().playFlightFile("airspaceNear.wav", producer);
        break;
    case VERYNEAR:
        SoundManager::instance().playFlightFile("airspaceVeryNear.wav", producer);
        break;
    case VIOLATED:
        SoundManager::instance().playFlightFile("airspaceViolated.wav", producer);
        break;
    case OK:
        break;
    }
}

// ──────────────────────────────────────────────────────────────────────────────
// assessConflicts — horizontal + vertical proximity check
// ──────────────────────────────────────────────────────────────────────────────

AirSpaceDistanceType AirSpaceThread::assessConflicts(int idx, const QPainterPath &local, bool evaluate)
{
    AirSpace &as = _p->airSpaceUnits[idx];

    // ── Horizontal proximity ─────────────────────────────────────────────────
    AirSpaceDistanceType hDist = AirSpaceDistanceType::OK;

    const bool drawable = pathDrawDistance.intersects(local);
    as.setDrawable(drawable);
    if (!evaluate)
        return OK;

    if (drawable) {
        if (pathNear.intersects(local)) {
            hDist = AirSpaceDistanceType::NEAR;

            if (pathVeryNear.intersects(local)) {
                hDist = AirSpaceDistanceType::VERYNEAR;

                if (local.contains(QPoint(0, 0)))
                    hDist = AirSpaceDistanceType::VIOLATED;
            }
        }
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

    return violation;
}

void AirSpaceThread::process() {
    // accessible serializes the existing input/parser geometry. The lightweight
    // work mutex lets an entry owner request retirement without waiting for it.
    {
        QMutexLocker lock(&mWorkMutex);
        if (mQuiescence.held) return;
        mWorkInFlight=true;
    }
    NavigationInput input;
    FlightWarningToken producer;
    {
        QMutexLocker lock(&mInputMutex);
        retireExpiredPosition();
        input = mInput;
        if (mInputValidity) {
            producer = input.source;
            producer.inputValidity = mInputValidity;
        }
    }
    if (input.positionAvailable)
        mapCenter = input.position;
    altitudeMeters = input.altitudeMeters;
    calculate(input, producer);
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
