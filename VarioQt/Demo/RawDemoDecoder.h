#ifndef RAWDEMODECODER_H
#define RAWDEMODECODER_H
#include "RawDemoRecord.h"

// Owner-thread, side-effect-free D2-A boundary. No FlightDataRouter/Live token,
// QObject callbacks, Aircraft setters, hardware or audio output are accessible.
class RawDemoDecoder {
public:
    enum class Result { Accepted, Suppressed, Rejected };
    struct Snapshot {
        RawDemoPlayer::Context context;
        qint64 recordedUtcMs = -1, sourceTimeMs = 0;
        bool fixValid = false, coordinateValid = false, gpsAltitudeValid = false;
        bool speedValid = false, courseValid = false, hdopValid = false, geoidValid = false;
        bool gvarFresh = false, varioAudioEligible = false;
        double latitude = 0, longitude = 0, gpsAltitudeM = 0;
        double groundSpeedMps = 0, courseDegrees = 0, hdop = 0, geoidM = 0;
        double verticalSpeedMps = 0, barometricAltitudeM = 0, dynamicPressureMbar = 0;
    };
    // Must be called from the authoritative player context before consuming a
    // returned/queued batch, especially immediately on seek/release/stop.
    // Observations themselves can NEVER authorize a new generation.
    bool synchronize(const RawDemoPlayer::Context &context);
    Result consume(const RawDemoPlayer::Observation &observation);
    const Snapshot &snapshot() const { return mSnapshot; }
private:
    Snapshot mSnapshot;
    RawDemoRecord::Timeline mTimeline;
    quint64 mActivation = 0, mEpoch = 0, mLastRecord = 0;
    qint64 mLastSource = -1;
    bool mBoundary = false, mHaveRecord = false, mRmcFix = false;
};
#endif
