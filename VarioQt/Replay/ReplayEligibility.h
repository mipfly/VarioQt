#ifndef REPLAYELIGIBILITY_H
#define REPLAYELIGIBILITY_H
#include "Avionics/TakeoffDetect.h"

// Pure local policy, evaluated from current facts at actual entry execution.
// An allowed result is not a reservation or permission to publish frames.
class ReplayEligibility {
public:
    enum class Reason { None, Boundary, DetectorUnavailable, DetectorBusy,
        Flight, TakeoffPending, LandingProcessing, LocalRecording, PostLandingDelay };
    struct Inputs {
        TakeoffDetect::Evidence detector;
        // Owner thread, LIVE, publication idle, no pending transition/reset.
        bool boundaryReady = false;
        bool aircraftStateKnown = false;
        bool aircraftFlying = false;
        // All local recording request/logging/start/stop/finalization work idle.
        // Unknown is false. This does not attest external IGC file closure.
        bool localRecordingInactive = false;
    };
    struct Result {
        Reason reason = Reason::DetectorUnavailable;
        bool allowed() const { return reason == Reason::None; }
    };
    static constexpr qint64 PostLandingDelayMs = 60000;
    static Result evaluate(const Inputs &);
};
#endif
