#include "Application/ReplayService.h"
#if defined(VARIOQT_DESKTOP) || defined(VARIOQT_DESKTOP_IGC)
#error OneX service policy cannot be compiled in a Desktop target
#endif

void ReplayService::configurePlatformPlayback(Capability, bool, FlightDataRouter &) {}
bool ReplayService::platformNoDataReady() const { return false; }
bool ReplayService::platformFixedRates() const { return false; }
bool ReplayService::applyPlatformRate() { return true; }
