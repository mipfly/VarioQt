#ifndef IGCFRAMEADAPTER_H
#define IGCFRAMEADAPTER_H

#include "Avionics/FlightDataFrame.h"
#include "IGC/IgcReplayReader.h"

// Pure, random-access conversion of an immutable reader snapshot. No source
// transition, publication, cursor, I/O or singleton access. The caller submits
// retained indices in order and keeps the snapshot/base identity unchanged for
// a source generation; the router remains responsible for admission.
class IgcFrameAdapter
{
public:
    enum class Error {
        None, InvalidRecording, IndexOutOfRange, InvalidSource,
        InvalidIdentity, IdentityOverflow, InvalidMetadata, InvalidSample,
        BackwardsTime, NonFiniteDerivative, InvalidFrame
    };
    struct Result {
        Error error = Error::None;
        // Invalid placeholder on failure; never publish without checking ok().
        FlightDataFrame frame;
        bool ok() const { return error == Error::None && frame.isValid(); }
    };

    // observationId = firstObservationId + retainedIndex, checked for overflow.
    // Equal timestamps still have distinct identities. Raw V fields may be
    // retained for diagnostics, but fix is Invalid and no derivatives are made.
    static Result convert(const IgcReplayReader::Result &recording,
                          int retainedIndex, const FlightSourceToken &source,
                          quint64 firstObservationId = 1);
};

#endif
