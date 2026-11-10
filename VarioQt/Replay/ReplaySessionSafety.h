#ifndef REPLAYSESSIONSAFETY_H
#define REPLAYSESSIONSAFETY_H
#include "Avionics/FlightAcquisition.h"

// Passive evidence contract only. No provider, commands, timers, ownership,
// playback or second lifecycle. A positive assessment never opens the router.
class ReplaySessionSafety {
public:
    enum class RecordingState { Unavailable, Unknown, Active, ConfirmedInactive };
    enum class Reason { None, LocalRecording, ServiceUnavailable, RecordingUnknown,
        RecordingActive, Unauthenticated, Context, Stale, Models, Ingress, Workers, Audio, Effects };
    struct RecordingEvidence {
        RecordingState state = RecordingState::Unavailable;
        bool authoritative = false;
        quint64 serviceInstance = 0, revision = 0, requestId = 0, liveGeneration = 0;
        qint64 observedMs = -1, inactiveUntilMs = -1;
        // The provider must attest ALL recording/finalization writers are closed
        // and inactivity remains reserved for this request until inactiveUntilMs.
        // Local START/STOP intent, process presence and silence are not evidence.
    };
    enum class Barrier { Unknown, Pending, Complete, Failed };
    struct QuiescenceEvidence {
        FlightSourceToken target;
        quint64 requestId = 0;
        Barrier models = Barrier::Unknown, ingress = Barrier::Unknown;
        Barrier workers = Barrier::Unknown, audio = Barrier::Unknown, effects = Barrier::Unknown;
        // Complete means actual owner completion for this exact target epoch.
        // Cancellation requested, logical fencing or sourceStateInvalidated are
        // insufficient for worker termination or PCM/alert drain acknowledgement.
    };
    static Reason recordingAdmission(const RecordingEvidence &e, qint64 nowMs,
                                     quint64 liveGeneration, quint64 requestId, bool localRecordingRequested,
                                     quint64 currentServiceInstance) {
        if (localRecordingRequested) return Reason::LocalRecording;
        if (!currentServiceInstance) return Reason::ServiceUnavailable;
        if (e.state == RecordingState::Unavailable) return Reason::ServiceUnavailable;
        if (e.state == RecordingState::Unknown) return Reason::RecordingUnknown;
        if (e.state == RecordingState::Active) return Reason::RecordingActive;
        if (e.state != RecordingState::ConfirmedInactive || !e.authoritative) return Reason::Unauthenticated;
        if (!requestId || e.requestId != requestId || e.liveGeneration != liveGeneration
                || e.serviceInstance != currentServiceInstance || !e.revision) return Reason::Context;
        if (nowMs < 0 || e.observedMs < 0 || e.observedMs > nowMs
                || e.inactiveUntilMs <= e.observedMs || nowMs >= e.inactiveUntilMs) return Reason::Stale;
        return Reason::None;
    }
    static Reason quiescence(const QuiescenceEvidence &e, FlightSourceToken target, quint64 requestId) {
        if (!requestId || e.requestId != requestId || !target.generation
                || (target.origin != FlightSourceOrigin::Live && target.origin != FlightSourceOrigin::Replay)
                || e.target.origin != target.origin || e.target.generation != target.generation) return Reason::Context;
        if (e.models != Barrier::Complete) return Reason::Models;
        if (e.ingress != Barrier::Complete) return Reason::Ingress;
        if (e.workers != Barrier::Complete) return Reason::Workers;
        if (e.audio != Barrier::Complete) return Reason::Audio;
        if (e.effects != Barrier::Complete) return Reason::Effects;
        return Reason::None;
    }
};
#endif
