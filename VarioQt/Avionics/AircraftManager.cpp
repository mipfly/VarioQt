#include "Avionics/FlightDataSession.h"
#include "AircraftManager.h"
#include "Ui/Warning.h"

#include "Application/VarioQSettings.h"
#include "WindManager.h"
#include "ThermalMap.h"

AircraftManager::AircraftManager(QObject *parent) : QObject(parent),
    flightTrail(1200)
{
    mTakeoffExists = false;
    connect(&aircraft, &Aircraft::coordChanged, this, [this](Coord coord) {
        if (aircraft.legacyFlightOutputsAllowed()
                && FlightDataSession::instance().allowsFlightSideEffects() && coord.isValid())
            mLivePersistenceCoord = coord;
    });

    connect(&takeoffDetect,&TakeoffDetect::takeoff,this,&AircraftManager::doTakeoff);
    connect(&takeoffDetect,&TakeoffDetect::landed,this,&AircraftManager::doLand);

    VarioQSettings settings;

    if (settings.contains("AircraftManager/LastLat") && settings.contains("AircraftManager/LastLon")) {
        Coord c;
        c.setLat(settings.value("AircraftManager/LastLat").toDouble());
        c.setLon(settings.value("AircraftManager/LastLon").toDouble());
        aircraft.setCoord(c);
        // Saved position is a persistence/display fallback, never a fresh fix.
        aircraft.invalidateSourceField(int(FlightDataRouter::Field::Coordinate));
    }
}

AircraftManager::~AircraftManager()
{
    if (!FlightDataSession::instance().allowsFlightSideEffects()) return;
    VarioQSettings settings;
    if (!mLivePersistenceCoord.isValid()) return;
    settings.setValue("AircraftManager/LastLat",mLivePersistenceCoord.getLat().toDouble());
    settings.setValue("AircraftManager/LastLon",mLivePersistenceCoord.getLon().toDouble());
}

bool AircraftManager::takeoffExists() const
{
    return mTakeoffExists;
}

bool AircraftManager::flying() const
{
    return mFlying;
}

void AircraftManager::doTakeoff()
{
    if (!aircraft.legacyFlightOutputsAllowed()
            || !FlightDataSession::instance().allowsFlightSideEffects()) return;
    aircraft.doTakeoff();
    mFlying = true;
    mTakeoffExists = true;
    Warning::showWarningSound(tr("INFO"),tr("Takeoff!"),5,"airland.wav");
}

void AircraftManager::doLand()
{
    if (!aircraft.legacyFlightOutputsAllowed()
            || !FlightDataSession::instance().allowsFlightSideEffects()) return;
    aircraft.doLand();
    mFlying = false;
    Warning::showWarningSound(tr("INFO"),tr("Landed!"),5,"applause3.wav");
}

void AircraftManager::resetSourceState()
{
    aircraft.resetSourceState();
    mFlying = false; mTakeoffExists = false;
    takeoffDetect.resetSourceState();
    resetSelectedHistory();
}

void AircraftManager::resetPositionHistory()
{
    flightTrail.resetSourceState(); lastLift.resetSourceState();
    ThermalMap::instance().resetSourceState(); mVarioObservedMs = -1;
}

void AircraftManager::resetSelectedHistory()
{
    resetPositionHistory(); WindManager::instance().resetSourceState();
    mHistoryTimeMs = -1;
}

bool AircraftManager::prepareHistoryTime(qint64 timestampMs, bool typed, bool discontinuity)
{
    if (timestampMs < 0) return false;
    if (mHistoryTimeMs >= 0 && timestampMs < mHistoryTimeMs) {
        resetSelectedHistory(); return false;
    }
    // Match the existing IGC continuity bound; do not bridge recording gaps.
    const bool gap = mHistoryTimeMs >= 0 && timestampMs - mHistoryTimeMs > 5000;
    if (discontinuity || typed != mHistoryTyped || (typed && gap))
        resetSelectedHistory();
    else if (gap)
        WindManager::instance().resetSourceState(); // LIVE trail and thermals are kept
    mHistoryTyped = typed; mHistoryTimeMs = timestampMs;
    ThermalMap::instance().advanceTo(timestampMs);
    return mHistoryRouter && aircraft.flightProcessingAllowed();
}

void AircraftManager::processHistoryPosition(Coord position, Height altitude, bool altitudeAvailable,
        FlightDataFrame::AltitudeReference reference, qint64 timestampMs, bool varioAvailable)
{
    const bool vario = varioAvailable && mVarioObservedMs >= 0
        && timestampMs >= mVarioObservedMs && timestampMs - mVarioObservedMs <= 5000;
    flightTrail.pushObservation(position, altitude, altitudeAvailable, aircraft.verticalSpeed(),
                               vario, timestampMs, reference);
    if (vario) ThermalMap::instance().pushObservation(position, aircraft.verticalSpeed(), timestampMs);
    if (vario) lastLift.pushCoordAt(position, timestampMs);
}

bool AircraftManager::bindFlightProcessing(FlightDataRouter &router)
{
    if (aircraft.flightDataRouter() != &router || !router.onOwnerThread()) return false;
    if (mHistoryRouter == &router) return true;
    for (const auto &connection : mHistoryConnections) disconnect(connection);
    mHistoryConnections.clear(); resetSelectedHistory();
    mHistoryRouter = &router; mHistoryCommit = 0;
    const auto scalarAllowed = [this] {
        return mHistoryRouter && mHistoryRouter->publicationActive()
            && mHistoryRouter->liveSideEffectsAllowed() && aircraft.legacyFlightOutputsAllowed();
    };
    mHistoryConnections << connect(&aircraft, &Aircraft::verticalSpeedChanged, this,
        [this, scalarAllowed](Speed speed) {
            if (!scalarAllowed()) return;
            const qint64 time = mHistoryRouter->nowMs();
            if (prepareHistoryTime(time, false)) {
                mVarioObservedMs = time; lastLift.pushVerticalSpeedAt(speed, time);
            }
        }, Qt::DirectConnection);
    mHistoryConnections << connect(&aircraft, &Aircraft::coordChanged, this,
        [this, scalarAllowed](Coord position) {
            using F = FlightDataRouter::Field;
            if (!scalarAllowed()) return;
            if (!mHistoryRouter->available(F::Fix) || !aircraft.available(F::Coordinate)) return;
            const qint64 time = mHistoryRouter->nowMs();
            if (!prepareHistoryTime(time, false)) return;
            // GGA publishes Coord before its separate height signal. Its own
            // qualified embedded altitude avoids joining an older GGA height.
            processHistoryPosition(position, Height::fromMeters(position.gpsHeight()),
                position.hasGpsHeight(), FlightDataFrame::AltitudeReference::DeviceReportedMsl, time, aircraft.available(F::VerticalSpeed));
        }, Qt::DirectConnection);
    mHistoryConnections << connect(&aircraft, &Aircraft::speedCourseChanged, this,
        [this, scalarAllowed](Speed speed, Angle course) {
            using F = FlightDataRouter::Field;
            if (!scalarAllowed()) return;
            const qint64 time = mHistoryRouter->nowMs();
            if (!prepareHistoryTime(time, false)) return;
            if (mHistoryRouter->available(F::Fix) && mHistoryRouter->available(F::Course)
                    && mHistoryRouter->available(F::GroundSpeed) && mHistoryRouter->available(F::SpeedCourse)
                    && aircraft.available(F::Course) && aircraft.available(F::GroundSpeed)
                    && aircraft.available(F::SpeedCourse))
                WindManager::instance().pushObservation(speed, course, time);
            else WindManager::instance().resetSourceState();
        }, Qt::DirectConnection);
    mHistoryConnections << connect(&aircraft, &Aircraft::primaryCompatibilityCommitted, this,
        [this](quint64 commit) {
            using F = FlightDataRouter::Field;
            if (!mHistoryRouter || !aircraft.flightProcessingAllowed()) return;
            const auto state = aircraft.primaryCompatibilityState();
            if (commit != state.lastCommit.commitId || commit <= mHistoryCommit) return;
            mHistoryCommit = commit;
            if (state.lastCommit.source.origin == FlightSourceOrigin::Demo) {
                resetSelectedHistory(); return; // DEMO keeps its existing separate service until replacement.
            }
            const auto &time = state.lastCommit.time;
            const qint64 timestamp = time.hasSourceElapsedTime ? time.sourceElapsedTimeMs
                : time.hasMeasurementTime ? time.measurementTimeMs : mHistoryRouter->nowMs();
            const auto continuity = state.lastCommit.continuity;
            const bool boundary = continuity == FlightDataFrame::Continuity::Break
                || continuity == FlightDataFrame::Continuity::NoPredecessor || !mHistoryTyped
                || mHistoryTimeMs < 0 || timestamp - mHistoryTimeMs > 5000;
            if (!prepareHistoryTime(timestamp, true, boundary)) return;
            if (boundary) mHistorySegmentCommit = commit;
            if (!aircraft.available(F::Fix)) { resetSelectedHistory(); return; }
            if (aircraft.primaryObservationChanged(F::Coordinate) && !aircraft.available(F::Coordinate))
                resetPositionHistory();
            const bool vario = aircraft.available(F::VerticalSpeed)
                && state.rawVerticalSpeed.stamp.commitId >= mHistorySegmentCommit;
            if (!vario) {
                mVarioObservedMs = -1; lastLift.resetSourceState(); flightTrail.invalidateInputs();
            } else if (aircraft.primaryObservationChanged(F::VerticalSpeed)) {
                mVarioObservedMs = timestamp;
                const bool intervalDerived = state.rawVerticalSpeed.data.provenance()
                    == FlightDataFrame::Provenance::IntervalDerived && state.rawVerticalSpeed.stamp.interval.supplied;
                lastLift.pushVerticalSpeedAt(aircraft.verticalSpeed(), timestamp,
                    intervalDerived ? state.rawVerticalSpeed.stamp.interval.startMs : -1);
            }
            if (!aircraft.available(F::GpsAltitude)) flightTrail.invalidateInputs();
            if (aircraft.primaryObservationChanged(F::Coordinate) && aircraft.available(F::Coordinate)) {
                const auto *altitude = state.gpsAltitude.data.value();
                processHistoryPosition(aircraft.coord(), aircraft.gpsHeight(), aircraft.available(F::GpsAltitude)
                    && state.gpsAltitude.stamp.commitId >= mHistorySegmentCommit,
                    altitude ? altitude->reference : FlightDataFrame::AltitudeReference::Unknown, timestamp, vario);
            }
            if (!aircraft.available(F::GroundSpeed) || !aircraft.available(F::Course))
                WindManager::instance().resetSourceState();
            else if (aircraft.primaryObservationChanged(F::GroundSpeed)
                    && aircraft.primaryObservationChanged(F::Course))
                WindManager::instance().pushObservation(aircraft.speed(), aircraft.course(), timestamp);
        }, Qt::DirectConnection);
    mHistoryConnections << connect(&router, &FlightDataRouter::sourceFieldUnavailable, this,
        [this](int field) {
            using F = FlightDataRouter::Field;
            const auto f = static_cast<F>(field);
            const bool live = mHistoryRouter
                && mHistoryRouter->transitionToken().origin == FlightSourceOrigin::Live;
            if (live && (f == F::Fix || f == F::Coordinate)) {
                flightTrail.invalidateInputs(); // trail and thermals survive an outage
                if (f == F::Fix) WindManager::instance().resetSourceState();
            }
            else if (f == F::Fix) resetSelectedHistory();
            else if (f == F::Coordinate) resetPositionHistory();
            else if (f == F::Course || f == F::GroundSpeed || f == F::SpeedCourse)
                WindManager::instance().resetSourceState();
            else if (f == F::VerticalSpeed) { mVarioObservedMs = -1; lastLift.resetSourceState(); flightTrail.invalidateInputs(); }
            else if (f == F::GpsAltitude) flightTrail.invalidateInputs();
        }, Qt::DirectConnection);
    mHistoryConnections << connect(&router, &FlightDataRouter::sourceResetRequired, this,
        [this](quint64) { resetSelectedHistory(); }, Qt::DirectConnection);
    mHistoryConnections << connect(&router, &QObject::destroyed, this,
        [this] { resetSelectedHistory(); }, Qt::DirectConnection);
    return true;
}
