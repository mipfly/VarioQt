#include "Application/SimulationPolicy.h"
#if defined(VARIOQT_DESKTOP) || defined(VARIOQT_DESKTOP_IGC) || defined(VARIOQT_DESKTOP_SIMULATOR)
#error OneX simulation policy cannot be compiled in a Desktop target
#endif
#include <QString>

// VarioQt ARM operates exclusively in LIVE mode: no DEMO, no Replay.
bool SimulationPolicy::sessionEntryAllowed() { return false; }
bool SimulationPolicy::demoAvailable() { return false; }
bool SimulationPolicy::replayActionAvailable() { return false; }
QString SimulationPolicy::demoMenuCaption() { return QString(); }
QString SimulationPolicy::demoMenuDescription() { return QString(); }
QString SimulationPolicy::replayActionCaption() { return QString(); }
void SimulationPolicy::replayActionRequested() {}
DemoFlightHistory *SimulationPolicy::demoHistory() { return nullptr; }
DemoUiHost *SimulationPolicy::createDemoUi(QWidget *, DemoUiHost::Hooks) { return nullptr; }
QObject *SimulationPolicy::createDemoAudio(FlightDataRouter &, VarioAudioInput &) { return nullptr; }
