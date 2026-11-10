#ifndef VARIOQT_PLAYBACK_POLICY_H
#define VARIOQT_PLAYBACK_POLICY_H

class FlightDataRouter;

// Stateless, link-selected policy only. Source, owner, recording and worker
// barriers stay in the shared session/router/service. No runtime policy setter.
namespace PlaybackPolicy {
using EntryCheck = bool (*)();
EntryCheck sessionEntryCheck();
bool noDataReplayEntry(const FlightDataRouter *router);
bool clockRateAllowed(int rate);
}

#endif
