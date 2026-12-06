#ifndef SIMULATORFLIGHTINPUT_H
#define SIMULATORFLIGHTINPUT_H
#if (!defined(VARIOQT_DESKTOP_SIMULATOR) && !defined(VARIOQT_DESKTOP)) || defined(__ARMEL__)
#error Simulator flight input is restricted to the native simulator build
#endif
#include <QString>
class QObject;
class FlightDataRouter;
// Returns empty unless an explicit, private, existing socket is supplied.
QString simulatorFlightSocket(const QString &legacySocket);
void observeSimulatorFlightInput(QObject *owner, FlightDataRouter *router);
#endif
