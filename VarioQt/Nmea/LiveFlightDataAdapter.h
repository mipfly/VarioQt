#ifndef LIVEFLIGHTDATAADAPTER_H
#define LIVEFLIGHTDATAADAPTER_H
#include "NmeaParser.h"
#include "Avionics/FlightDataRouter.h"
// Parser and router must share the application thread. All connections direct;
// router-to-model connections must also be direct (no untagged queued payloads).
void connectLiveFlightData(NmeaParser &parser, FlightDataRouter &router);
#endif
