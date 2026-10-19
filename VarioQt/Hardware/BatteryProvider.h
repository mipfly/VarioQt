// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef BATTERY_PROVIDER_H
#define BATTERY_PROVIDER_H

#include <cstdint>
#include <string>

// Standalone single-owner core. No Qt, I/O, timers, navigation or global state.
class BatteryProvider
{
public:
    enum class PercentageSource { Unavailable, CalibratedVoltage, ReportedLevel };
    struct Snapshot {
        bool voltageValid = false;
        int32_t voltageUv = 0;
        int32_t smoothedVoltageUv = 0;
        int64_t voltageObservedAtMs = -1;
        bool reportedLevelValid = false;
        int reportedLevel = 0;
        int64_t levelObservedAtMs = -1;
        bool chargingValid = false;
        bool charging = false;
        int64_t chargingObservedAtMs = -1;
        bool percentageValid = false;
        int percentage = 0;
        PercentageSource percentageSource = PercentageSource::Unavailable;
    };

    // Positive timeout required; 10 seconds is provisional, not measured cadence.
    explicit BatteryProvider(int64_t timeoutMs = 10000);

    // All times share one caller-owned monotonic clock (nonnegative milliseconds).
    // IDs are strictly increasing per admitted sentence for this core's lifetime,
    // including across reset. Equal timestamps with distinct IDs are permitted.
    // Returns false for framing/checksum/time/order rejection; present-invalid
    // fields are accepted observations which invalidate only those fields.
    bool ingest(const std::string &sentence, int64_t observedAtMs,
                int64_t nowMs, uint64_t observationId);
    bool expire(int64_t nowMs);
    // Reset is also the explicit invalidate-all operation. Retains ID/time fences
    // so delayed pre-reset delivery cannot revive data. New receipts must be
    // strictly later than the reset timestamp (same-ms receipts fail closed).
    bool reset(int64_t nowMs);
    Snapshot snapshot() const { return mSnapshot; } // immutable detached copy
    int64_t timeoutMs() const { return mTimeoutMs; }

private:
    struct Field {
        bool valid = false;
        int32_t value = 0;
        int64_t at = -1;
    };
    bool advanceTime(int64_t nowMs);
    void publish();
    const int64_t mTimeoutMs;
    int64_t mNowMs = -1;
    int64_t mLastObservedMs = -1;
    int64_t mResetAtMs = -1;
    uint64_t mLastId = 0;
    Field mVoltage, mLevel, mCharging;
    int32_t mSmoothedUv = 0;
    Snapshot mSnapshot;
};
#endif
