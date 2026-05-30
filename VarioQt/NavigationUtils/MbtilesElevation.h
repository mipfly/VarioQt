#ifndef MBTILESELEVATION_H
#define MBTILESELEVATION_H

#include <QMutex>
#include <QStringList>
#include <QtGlobal>

#include "Coord.h"

class MbtilesElevation
{
public:
    // Public so callers can interpret the raw array.
    static constexpr int    TILE_PX = 256;
    static constexpr qint16 NO_DATA = -32768;

    MbtilesElevation();
    ~MbtilesElevation();

    // Returns ground elevation in metres AMSL, or -1000 when no data.
    int getElevation(Coord coord);

    // Returns a pointer into the tile cache for the given XYZ tile.
    // The pointed-to array is 256×256 qint16 values.
    // For map zoom > ZOOM_BEST the returned pointer is the parent tile;
    // outStartX/Y and outSubSize describe the sub-region that corresponds
    // to this map tile (used by the caller to sample the right pixels).
    // Returns nullptr when the tile is unavailable.
    // Pointer is valid until the next loadTile() call that evicts that slot
    // — safe within a single loadTileGrid() pass (no re-entrancy on main thread).
    const qint16 *getElevationData(int mapZoom, int mapTileX, int mapTileY_xyz,
                                    int &outStartX, int &outStartY, int &outSubSize);

private:
    static constexpr int CACHE_SLOTS = 16;
    static constexpr int ZOOM_BEST   = 11;
    static constexpr int ZOOM_MIN    = 7;

    struct TileEntry {
        int zoom = -1;
        int x    = -1;
        int y    = -1;   // TMS Y
        qint16 elev[TILE_PX * TILE_PX];
    };

    TileEntry   mCache[CACHE_SLOTS];
    int         mNextEvict = 0;
    QStringList mDbNames;
    QMutex      mMutex;   // guards cache; allows concurrent AglHeightBox + map loading

    void openDatabases();
    const TileEntry *findInCache(int zoom, int x, int tmsY) const;
    const TileEntry *loadTile(int zoom, int x, int tmsY);
    int  sampleAt(int zoom, double lat, double lon);
};

#endif // MBTILESELEVATION_H
