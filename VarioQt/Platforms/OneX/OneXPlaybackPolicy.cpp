#include "Application/PlaybackPolicy.h"
#if defined(VARIOQT_DESKTOP) || defined(VARIOQT_DESKTOP_IGC)
#error OneX playback policy cannot be compiled in a Desktop target
#endif
#include "Avionics/FlightDataRouter.h"

extern bool canEnterProductionReplay();

PlaybackPolicy::EntryCheck PlaybackPolicy::sessionEntryCheck() { return canEnterProductionReplay; }
bool PlaybackPolicy::noDataReplayEntry(const FlightDataRouter *) { return false; }
bool PlaybackPolicy::clockRateAllowed(int rate) { return rate == 1 || rate == 2 || rate == 4 || rate == 16; }
bool FlightDataRouter::platformReplayPublication(ReplayPublication) { return false; }
FlightDataRouter::ReplayPublication FlightDataRouter::platformSingletonPublication() { return ReplayPublication::Disabled; }
