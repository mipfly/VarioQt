#ifndef FLIGHTWARNINGTOKEN_H
#define FLIGHTWARNINGTOKEN_H
#include "FlightDataSession.h"

// Capture at the observation/producer boundary, never when delivering a delayed
// result. Preserve the existing LIVE/DEMO alert policy; Replay never qualifies.
// System warnings continue using their existing unqualified path. This ticket
// never authorizes recording, telemetry, persistence or other LIVE-only effects.
struct FlightWarningToken {
    quint64 generation = 0;
    bool valid = false;
    static FlightWarningToken capture() {
        const auto &s = FlightDataSession::instance();
        FlightWarningToken t; t.generation = s.generation();
        t.valid = (s.allowsFlightSideEffects() || s.isDemo()) && t.generation == s.generation();
        return t;
    }
    bool current() const {
        const auto &s = FlightDataSession::instance();
        return valid && generation == s.generation() && (s.allowsFlightSideEffects() || s.isDemo());
    }
};
#endif
