#include "AirspaceManager.h"

AirspaceManager::AirspaceManager()
{
    airspaceThread.start();
}

AirspaceManager::~AirspaceManager()
{
    airspaceThread.stop();
    airspaceThread.wait();
}
