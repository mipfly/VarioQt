#ifndef AIRSPACEWARNINGPOLICY_H
#define AIRSPACEWARNINGPOLICY_H

#include "Airspace/OpenAirParser.h"
#include "Avionics/FlightWarningToken.h"
#include <QHash>

class AirspaceWarningPolicy
{
public:
    using Conflicts = QHash<QString, AirSpaceDistanceType>;

    // Each entry is an active conflict, keyed by the existing file/name key.
    // The caller supplies monotonic elapsed milliseconds.
    AirSpaceDistanceType evaluate(Conflicts conflicts, FlightWarningToken producer, qint64 nowMs, bool suppressPeriodic = false);
    void reset();

private:
    static constexpr qint64 RepetitionMs = 130000;
    Conflicts mPrevious;
    quint64 mGeneration = 0;
    qint64 mLastWarningMs = -1;
};

#endif // AIRSPACEWARNINGPOLICY_H
