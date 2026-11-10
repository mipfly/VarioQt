#ifndef VARIOQT_FLIGHT_MODEL_BINDINGS_H
#define VARIOQT_FLIGHT_MODEL_BINDINGS_H

class FlightDataRouter;

// Install once at the corresponding HardwareManager constructor call sites.
// Groups stay separate to preserve interleaving with device/service wiring.
// No QObject or model is owned here; connections retain their original receivers.
namespace FlightModelBindings {
void installAircraftBindings();
void installNavigationBindings();
FlightDataRouter &installSourceProcessingBindings();
}

#endif
