#ifndef ELEVATIONMANAGER_H
#define ELEVATIONMANAGER_H

#include "Elevation.h"

class ElevationManager
{
    explicit ElevationManager();
    virtual ~ElevationManager() {}
public:
    static ElevationManager & instance()
    {
        static ElevationManager instance;
        return instance;
    }
    Elevation elevation;
};

#endif // ELEVATIONMANAGER_H
