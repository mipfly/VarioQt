#include "Application/SimulationPolicy.h"
#if defined(__arm__) || defined(__aarch64__)
#error Desktop simulation policy cannot be compiled in the ARM target
#endif
#include "Demo/DemoService.h"

// The history widgets read exactly what they read before the policy existed.
DemoFlightHistory *SimulationPolicy::demoHistory() { return &DemoService::instance().history(); }
