#ifndef ELEVATIONMANAGER_H
#define ELEVATIONMANAGER_H

#include "Elevation.h"
#include "MbtilesElevation.h"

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
    Elevation elevation;          // SRTM .hgt reader (legacy)
    MbtilesElevation mbtiles;     // ground elevation from the map's terrain-RGB layer
};

#endif // ELEVATIONMANAGER_H
