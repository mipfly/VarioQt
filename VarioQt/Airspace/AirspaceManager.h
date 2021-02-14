#ifndef AIRSPACEMANAGER_H
#define AIRSPACEMANAGER_H

#include "Threads/AirspaceThread.h"

class AirspaceManager
{
    explicit AirspaceManager();
    virtual ~AirspaceManager();
public:
    static AirspaceManager & instance()
    {
        static AirspaceManager instance;
        return instance;
    }
    AirSpaceThread airspaceThread;
};

#endif // AIRSPACEMANAGER_H
