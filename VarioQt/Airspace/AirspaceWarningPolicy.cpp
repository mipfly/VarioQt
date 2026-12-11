#include "AirspaceWarningPolicy.h"
#include <algorithm>

AirSpaceDistanceType AirspaceWarningPolicy::evaluate(Conflicts conflicts,
                                                     FlightWarningToken producer, qint64 nowMs, bool suppressPeriodic)
{
    if (!producer.current())
        return OK;

    if (mGeneration != producer.generation) {
        reset();
        mGeneration = producer.generation;
    }

    if (conflicts.isEmpty()) {
        reset();
        return OK;
    }

    bool warningDue = mLastWarningMs < 0 || (!suppressPeriodic && nowMs - mLastWarningMs >= RepetitionMs);
    AirSpaceDistanceType highest = OK;
    for (auto conflict = conflicts.cbegin(); conflict != conflicts.cend(); ++conflict) {
        highest = std::max(highest, conflict.value());
        warningDue |= conflict.value() > mPrevious.value(conflict.key(), OK);
    }
    mPrevious.swap(conflicts);

    if (!warningDue)
        return OK;

    // One request represents the complete current set, including simultaneous
    // new conflicts. Repetition is measured from that request for the set.
    mLastWarningMs = nowMs;
    return highest;
}

void AirspaceWarningPolicy::reset()
{
    mPrevious.clear();
    mLastWarningMs = -1;
}
