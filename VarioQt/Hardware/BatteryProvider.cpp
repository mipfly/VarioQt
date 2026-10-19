// SPDX-License-Identifier: GPL-3.0-or-later
#include "BatteryProvider.h"
#include "BatterySoc.h"
#include <limits>
#include <initializer_list>
#include <stdexcept>

namespace {
struct DecodedField {
    bool present = false;
    bool valid = false;
    int32_t value = 0;
};

// No signs, whitespace, exponents, decimal fractions, locale or narrowing.
bool decimal(const std::string &s, int32_t maximum, int32_t &value)
{
    if (s.empty() || s.size() > 10) return false;
    int32_t n = 0;
    for (char c : s) {
        if (c < '0' || c > '9') return false;
        const int digit = c - '0';
        if (n > maximum / 10 || (n == maximum / 10 && digit > maximum % 10))
            return false;
        n = n * 10 + digit;
    }
    value = n;
    return true;
}

int hex(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

bool decode(const std::string &input, DecodedField (&fields)[3])
{
    // Bound input work, then strip only one conventional sentence terminator.
    if (input.size() > 128) return false;
    std::string s = input;
    if (!s.empty() && s.back() == '\n') s.pop_back();
    if (!s.empty() && s.back() == '\r') s.pop_back();
    for (unsigned char c : s) if (c < 32 || c > 126) return false;
    if (s.compare(0, 6, "$GBAT,") != 0) return false;
    const auto star = s.find('*');
    if (star != std::string::npos) {
        const size_t digits = s.size() - star - 1;
        // Also support legacy unpadded hex; never ignore a supplied checksum.
        if (digits < 1 || digits > 2) return false;
        int supplied = 0;
        for (size_t i = star + 1; i < s.size(); ++i) {
            const int n = hex(s[i]);
            if (n < 0) return false;
            supplied = supplied * 16 + n;
        }
        unsigned char computed = 0;
        for (size_t i = 1; i < star; ++i) computed ^= static_cast<unsigned char>(s[i]);
        if (computed != supplied) return false;
        s.resize(star);
    }
    size_t begin = 6;
    std::string parts[3];
    for (int i = 0; i < 3; ++i) {
        const auto comma = s.find(',', begin);
        if ((i < 2 && comma == std::string::npos)
                || (i == 2 && comma != std::string::npos)) return false;
        parts[i] = s.substr(begin, comma == std::string::npos ? comma : comma - begin);
        if (i < 2) begin = comma + 1;
    }
    for (int i = 0; i < 3; ++i) fields[i].present = !parts[i].empty();
    int32_t raw = 0;
    fields[0].valid = decimal(parts[0], std::numeric_limits<int32_t>::max() / 10000, raw)
            && raw > 0;
    if (fields[0].valid) fields[0].value = raw * 10000;
    fields[1].valid = decimal(parts[1], 100, fields[1].value);
    fields[2].valid = parts[2] == "0" || parts[2] == "1";
    if (fields[2].valid) fields[2].value = parts[2] == "1" ? 1 : 0;
    return true;
}
} // namespace

BatteryProvider::BatteryProvider(int64_t timeoutMs) : mTimeoutMs(timeoutMs)
{
    if (timeoutMs <= 0) throw std::invalid_argument("battery timeout must be positive");
}

bool BatteryProvider::advanceTime(int64_t nowMs)
{
    if (nowMs < 0 || nowMs < mNowMs) return false;
    mNowMs = nowMs;
    for (Field *f : {&mVoltage, &mLevel, &mCharging}) {
        // Qualified timestamps are nonnegative and <= now; subtraction is safe.
        if (f->valid && nowMs - f->at >= mTimeoutMs) {
            f->valid = false;
            f->value = 0;
        }
    }
    if (!mVoltage.valid) mSmoothedUv = 0;
    return true;
}

bool BatteryProvider::ingest(const std::string &sentence, int64_t observedAtMs,
                             int64_t nowMs, uint64_t observationId)
{
    if (!advanceTime(nowMs)) return false;
    DecodedField decoded[3];
    if (!decode(sentence, decoded) || observationId <= mLastId
            || observedAtMs < 0 || observedAtMs > nowMs
            || observedAtMs < mLastObservedMs || observedAtMs <= mResetAtMs
            || nowMs - observedAtMs >= mTimeoutMs) {
        publish(); // May expire old data, but rejected input never refreshes it.
        return false;
    }
    mLastId = observationId;
    mLastObservedMs = observedAtMs;
    Field *fields[] = {&mVoltage, &mLevel, &mCharging};
    for (int i = 0; i < 3; ++i) {
        if (!decoded[i].present) continue;
        fields[i]->at = observedAtMs;
        fields[i]->valid = decoded[i].valid;
        fields[i]->value = decoded[i].valid ? decoded[i].value : 0;
    }
    if (decoded[0].present) {
        if (!mVoltage.valid) mSmoothedUv = 0;
        else if (mSmoothedUv == 0) mSmoothedUv = mVoltage.value;
        else mSmoothedUv += static_cast<int32_t>(
                    (static_cast<int64_t>(mVoltage.value) - mSmoothedUv) / 30);
    }
    publish();
    return true;
}

bool BatteryProvider::expire(int64_t nowMs)
{
    if (!advanceTime(nowMs)) return false;
    publish();
    return true;
}

bool BatteryProvider::reset(int64_t nowMs)
{
    if (!advanceTime(nowMs)) return false;
    mVoltage = Field(); mLevel = Field(); mCharging = Field();
    mSmoothedUv = 0;
    mResetAtMs = nowMs;
    publish();
    return true;
}

void BatteryProvider::publish()
{
    Snapshot s;
    s.voltageValid = mVoltage.valid;
    s.voltageUv = mVoltage.value;
    s.smoothedVoltageUv = mSmoothedUv;
    s.voltageObservedAtMs = mVoltage.at;
    s.reportedLevelValid = mLevel.valid;
    s.reportedLevel = mLevel.value;
    s.levelObservedAtMs = mLevel.at;
    s.chargingValid = mCharging.valid;
    s.charging = mCharging.valid && mCharging.value == 1;
    s.chargingObservedAtMs = mCharging.at;
    if (mVoltage.valid) {
        s.percentageValid = true;
        s.percentage = BatterySoc::percentFromVoltage(mSmoothedUv);
        s.percentageSource = PercentageSource::CalibratedVoltage;
    } else if (mLevel.valid) {
        s.percentageValid = true;
        s.percentage = mLevel.value;
        s.percentageSource = PercentageSource::ReportedLevel;
    }
    mSnapshot = s;
}
