#include "ReplayEligibility.h"

constexpr qint64 ReplayEligibility::PostLandingDelayMs;

ReplayEligibility::Result ReplayEligibility::evaluate(const Inputs &in) {
    Result out;
    const auto refuse = [&](Reason reason) { out.reason = reason; return out; };
    if (!in.boundaryReady) return refuse(Reason::Boundary);
    const auto &d = in.detector;
    if (!d.known || !in.aircraftStateKnown || d.pendingCount < 0)
        return refuse(Reason::DetectorUnavailable);
    if (d.landingPending) return refuse(Reason::LandingProcessing);
    if (d.flying || d.flightActive || in.aircraftFlying) return refuse(Reason::Flight);
    if (d.evaluating) return refuse(Reason::DetectorBusy);
    if (d.pendingCount) return refuse(Reason::TakeoffPending);
    if (!d.hasTakenOff && (d.landingCompleted || d.elapsedSinceLandingMs != -1))
        return refuse(Reason::DetectorUnavailable);
    if (d.hasTakenOff && !d.landingCompleted) return refuse(Reason::Flight);
    if (!in.localRecordingInactive) return refuse(Reason::LocalRecording);
    if (d.hasTakenOff) {
        if (d.elapsedSinceLandingMs < 0) return refuse(Reason::DetectorUnavailable);
        if (d.elapsedSinceLandingMs < PostLandingDelayMs) return refuse(Reason::PostLandingDelay);
    }
    out.reason = Reason::None;
    return out;
}
