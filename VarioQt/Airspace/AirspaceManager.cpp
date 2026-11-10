#ifdef VARIOQT_DESKTOP_IGC
#include "Desktop/DesktopIgc.h"
#endif
#include "AirspaceManager.h"

AirspaceManager::AirspaceManager()
{
#ifdef VARIOQT_DESKTOP_IGC
    if (!DesktopIgc::requested())
#endif
        airspaceThread.start();
}

AirspaceManager::~AirspaceManager()
{
    airspaceThread.stop();
    airspaceThread.wait();
}
