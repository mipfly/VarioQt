#include "AircraftManager.h"
#include "VarioAverageManager.h"
#include "GroundSpeedAverage.h"
#include "GlideManager.h"
#include <memory>

bool AircraftManager::bindTemporalProcessing(FlightDataRouter &router)
{
    using R = FlightDataRouter;
    using F = FlightDataFrame;
    if (aircraft.flightDataRouter() != &router || !router.onOwnerThread()) return false;
    if (mTemporalRouter == &router) return true;
    for (const auto &connection : mTemporalConnections) disconnect(connection);
    mTemporalConnections.clear(); mTemporalRouter = &router;
    auto &vario = VarioAverageManager::instance();
    auto &glide = GlideManager::instance();
    auto &ground = GroundSpeedAverage::instance();
    ground.bindRouter(router);
    struct State {
        quint64 commit = 0, segment = 0;
        qint64 time = -1, speedTime = -1;
        bool typed = false;
        F::AltitudeReference reference = F::AltitudeReference::Unknown;
        F::AltitudeBasis basis = F::AltitudeBasis::None;
    };
    auto state = std::make_shared<State>();
    const auto reset = [state, &vario, &glide, &ground] {
        const quint64 commit = state->commit;
        *state = State(); state->commit = commit;
        vario.resetSourceState(); glide.resetSourceState(); ground.reset();
    };
    reset();
    const auto prepare = [state, reset](qint64 time, bool typed, bool boundary) {
        if (time < 0) { reset(); return false; }
        if (boundary || typed != state->typed || (state->time >= 0
                && (time < state->time || time - state->time > 5000))) reset();
        state->time = time; state->typed = typed; return true;
    };
    const auto scalarAllowed = [this] {
        return mTemporalRouter && mTemporalRouter->publicationActive()
            && mTemporalRouter->liveSideEffectsAllowed() && aircraft.legacyFlightOutputsAllowed();
    };
    mTemporalConnections << connect(&aircraft, &Aircraft::speedChanged, this,
        [this, state, prepare, scalarAllowed](Speed) {
            if (!scalarAllowed()) return;
            const qint64 time = mTemporalRouter->nowMs();
            if (prepare(time, false, false)) state->speedTime = time;
        }, Qt::DirectConnection);
    mTemporalConnections << connect(&router, &R::varioVerticalSpeedChanged, this,
        [this, state, prepare, scalarAllowed, &vario, &glide](Speed speed) {
            if (!scalarAllowed()) return;
            const qint64 time = mTemporalRouter->nowMs();
            if (!prepare(time, false, false)) return;
            vario.pushObservation(speed, time);
            if (aircraft.available(R::Field::GroundSpeed) && mTemporalRouter->available(R::Field::Fix)
                    && state->speedTime >= 0 && time >= state->speedTime && time - state->speedTime <= 5000)
                glide.pushObservation(aircraft.speed(), speed, time);
            else glide.resetSourceState();
        }, Qt::DirectConnection);
    mTemporalConnections << connect(&aircraft, &Aircraft::primaryCompatibilityCommitted, this,
        [this, state, prepare, reset, &vario, &glide, &ground](quint64 commit) {
            if (!mTemporalRouter || !aircraft.flightProcessingAllowed()) return;
            const auto frame = aircraft.primaryCompatibilityState();
            if (frame.lastCommit.commitId != commit || commit <= state->commit) return;
            state->commit = commit;
            if (frame.lastCommit.source.origin == FlightSourceOrigin::Demo) { reset(); return; }
            const auto &clock = frame.lastCommit.time;
            // Typed calculations require a source timestamp, including typed LIVE.
            const qint64 time = frame.lastCommit.source.origin == FlightSourceOrigin::Live
                ? (clock.hasMeasurementTime ? clock.measurementTimeMs : -1)
                : (clock.hasSourceElapsedTime ? clock.sourceElapsedTimeMs : -1);
            const auto continuity = frame.lastCommit.continuity;
            const bool boundary = continuity == F::Continuity::Break || continuity == F::Continuity::NoPredecessor;
            if (!prepare(time, true, boundary)) return;
            if (!state->segment) state->segment = commit;
            const bool speed = aircraft.available(R::Field::GroundSpeed) && aircraft.available(R::Field::Fix)
                && frame.groundSpeed.stamp.commitId >= state->segment;
            const bool vertical = aircraft.available(R::Field::VerticalSpeed)
                && frame.rawVerticalSpeed.stamp.commitId >= state->segment;
            if (!speed) { ground.reset(); glide.resetSourceState(); state->speedTime = -1; }
            else if (aircraft.primaryObservationChanged(R::Field::GroundSpeed)) {
                const auto &stamp = frame.groundSpeed.stamp;
                const bool derived = frame.groundSpeed.data.provenance() == F::Provenance::IntervalDerived;
                ground.addObservation(time, aircraft.speed(), derived && stamp.interval.supplied ? stamp.interval.startMs : -1);
                state->speedTime = time;
            }
            ground.setObservationTime(time);
            if (!vertical) { vario.resetSourceState(); glide.resetSourceState(); return; }
            if (!aircraft.primaryObservationChanged(R::Field::VerticalSpeed)) return;
            const auto &stamp = frame.rawVerticalSpeed.stamp;
            const bool derived = frame.rawVerticalSpeed.data.provenance() == F::Provenance::IntervalDerived;
            const qint64 start = derived && stamp.interval.supplied ? stamp.interval.startMs : -1;
            vario.pushObservation(aircraft.verticalSpeed(), time, start);
            if (!aircraft.flightProcessingAllowed() || mTemporalRouter->transitionPending()) return;
            // Glide is a ratio of ground speed to vertical speed. It does not
            // subtract altitude values. For altitude-derived sink, require its
            // declared datum/basis and the same current altitude reference.
            bool altitudeCompatible = true;
            if (derived) {
                const auto &interval = stamp.interval;
                const auto &altitude = interval.verticalSpeedBasis == F::AltitudeBasis::Gps
                    ? frame.gpsAltitude : frame.barometricAltitude;
                const auto *value = altitude.data.value();
                altitudeCompatible = interval.supplied && interval.verticalSpeedReference != F::AltitudeReference::Unknown
                    && interval.verticalSpeedBasis != F::AltitudeBasis::None && value
                    && altitude.stamp.commitId >= state->segment
                    && value->reference == interval.verticalSpeedReference;
                if (state->reference != interval.verticalSpeedReference || state->basis != interval.verticalSpeedBasis)
                    glide.resetSourceState();
                state->reference = interval.verticalSpeedReference; state->basis = interval.verticalSpeedBasis;
                // No joining ground speed from a different support interval.
                if (frame.groundSpeed.data.provenance() == F::Provenance::IntervalDerived)
                    altitudeCompatible = altitudeCompatible && frame.groundSpeed.stamp.interval.startMs == start
                        && frame.groundSpeed.stamp.interval.endMs == time;
            } else if (state->basis != F::AltitudeBasis::None) {
                glide.resetSourceState(); state->basis = F::AltitudeBasis::None;
                state->reference = F::AltitudeReference::Unknown;
            }
            if (speed && altitudeCompatible && state->speedTime >= 0 && time >= state->speedTime
                    && time - state->speedTime <= 5000)
                glide.pushObservation(aircraft.speed(), aircraft.verticalSpeed(), time, start);
            else glide.resetSourceState();
        }, Qt::DirectConnection);
    mTemporalConnections << connect(&router, &R::sourceFieldUnavailable, this,
        [&vario, &glide, &ground, state](int field) {
            if (field == int(R::Field::VerticalSpeed)) { vario.resetSourceState(); glide.resetSourceState(); }
            if (field == int(R::Field::GroundSpeed) || field == int(R::Field::Fix)) {
                ground.reset(); glide.resetSourceState(); state->speedTime = -1;
            }
        }, Qt::DirectConnection);
    mTemporalConnections << connect(&router, &R::sourceResetRequired, this, [reset](quint64) { reset(); }, Qt::DirectConnection);
    mTemporalConnections << connect(&router, &QObject::destroyed, this, reset, Qt::DirectConnection);
    return true;
}
