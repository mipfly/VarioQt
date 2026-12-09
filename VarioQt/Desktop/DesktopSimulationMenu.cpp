#include "Application/SimulationPolicy.h"
#if defined(__arm__) || defined(__aarch64__)
#error Desktop simulation policy cannot be compiled in the ARM target
#endif
#include <QCoreApplication>

// Menu presence only (no service links): the Desktop keeps DEMO and the Replay action.
bool SimulationPolicy::demoAvailable() { return true; }
bool SimulationPolicy::replayActionAvailable() { return true; }
QString SimulationPolicy::demoMenuCaption() { return QStringLiteral("DEMO"); }
QString SimulationPolicy::demoMenuDescription()
{
    return QCoreApplication::translate("MainMenu", "Recorded raw.log demonstration; no recording or transmission");
}
QString SimulationPolicy::replayActionCaption() { return QCoreApplication::translate("FlightActionsMenu", "Replay"); }
