#ifndef VARIOQT_SIMULATION_POLICY_H
#define VARIOQT_SIMULATION_POLICY_H

#include "Demo/DemoUiHost.h"
#include <QString>

class DemoFlightHistory;
class FlightDataRouter;
class QObject;
class QWidget;
class VarioAudioInput;

// Stateless, link-selected policy for DEMO and Replay presence. The OneX
// production target links Platforms/OneX/OneXSimulationPolicy.cpp, which makes
// every simulation mode unavailable; the Desktop target links the Desktop
// implementations. No runtime setter and no #ifdef in shared algorithms.
namespace SimulationPolicy {
// Entry gate, linked separately so session-only tests need no UI services.
bool sessionEntryAllowed();

bool demoAvailable();
bool replayActionAvailable();
QString demoMenuCaption();
QString demoMenuDescription();
QString replayActionCaption();
void replayActionRequested();
DemoFlightHistory *demoHistory();
// Both return null when DEMO is unavailable; ownership passes to the caller.
DemoUiHost *createDemoUi(QWidget *window, DemoUiHost::Hooks hooks);
QObject *createDemoAudio(FlightDataRouter &router, VarioAudioInput &input);
}

#endif
