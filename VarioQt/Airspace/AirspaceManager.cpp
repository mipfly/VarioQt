#include "AirspaceManager.h"

AirspaceManager::AirspaceManager()
{
    airspaceThread.start();
}

AirspaceManager::~AirspaceManager()
{
    airspaceThread.quit();
    airspaceThread.wait();
}
