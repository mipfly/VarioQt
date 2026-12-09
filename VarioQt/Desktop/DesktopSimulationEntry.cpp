#include "Application/SimulationPolicy.h"

// Desktop keeps every existing simulation entry; the session's own guards apply.
bool SimulationPolicy::sessionEntryAllowed() { return true; }
