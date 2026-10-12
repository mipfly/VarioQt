#include "MbtilesElevation.h"

#include <QAtomicInt>
#include <QDir>
#include <QImage>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QVariant>
#include <QDebug>
#include <cmath>

#include "Maps/MapUtils.h"

// Out-of-class definitions required by C++11/14 when the constants are ODR-used
// (passed to functions, used in NEON intrinsics, etc.).  C++17 makes these implicit.
constexpr int    MbtilesElevation::TILE_PX;
constexpr qint16 MbtilesElevation::NO_DATA;

#ifdef VARIOQT_DESKTOP
static const QString MAP_DIR = QStringLiteral("maps");
#else
#ifdef __ARMEL__
static const QString MAP_DIR = QStringLiteral("/mnt/mipfly/maps");
#else
/* Desktop: the map work drive if it happens to be mounted, otherwise a "maps"
   directory beside the other runtime resources. That fallback is what the
   device itself effectively uses -- on the instrument the path above resolves
   to the working directory -- and it is how ui/, airspace/ and waypointFiles/
   are already found, so a desktop run with a maps/ directory now behaves like
   the device instead of silently finding no map and no terrain. */
static const QString MAP_DIR =
        QDir(QStringLiteral("/media/mipi/16D782E44921F5BE/MapWork/Romania")).exists()
            ? QStringLiteral("/media/mipi/16D782E44921F5BE/MapWork/Romania")
            : QStringLiteral("maps");
#endif
#endif

MbtilesElevation::MbtilesElevation()
{
    openDatabases();
}

MbtilesElevation::~MbtilesElevation()
{
    for (const QString &name : qAsConst(mDbNames))
        QSqlDatabase::removeDatabase(name);
}

void MbtilesElevation::openDatabases()
{
    // Each instance gets a distinct connection-name prefix. There are now two
    // live instances — MapPlot's (terrain shading) and ElevationManager's (AGL)
    // — and a shared name would make the second one collide with the first's
    // connections and open nothing.
    static QAtomicInt instanceCounter(0);
    const int instanceId = instanceCounter.fetchAndAddOrdered(1);

    QDir dir(MAP_DIR);
    const QStringList files = dir.entryList(QStringList() << "*.mbtiles", QDir::Files);

    for (const QString &file : files) {
        const QString connName = QStringLiteral("elev_%1_").arg(instanceId) + file;
        if (QSqlDatabase::contains(connName)) continue;

        QSqlDatabase db = QSqlDatabase::addDatabase("QSQLITE", connName);
        db.setDatabaseName(MAP_DIR + "/" + file);

        if (db.open()) {
            QSqlQuery q(db);
            q.exec("PRAGMA cache_size = 32");
            q.exec("PRAGMA query_only = ON");
            mDbNames.append(connName);
            qDebug() << "Elevation db opened:" << file;
        } else {
            QSqlDatabase::removeDatabase(connName);
            qDebug() << "Failed to open elevation db:" << file;
        }
    }
}

const MbtilesElevation::TileEntry *MbtilesElevation::findInCache(int zoom, int x, int tmsY) const
{
    for (int i = 0; i < CACHE_SLOTS; i++) {
        if (mCache[i].zoom == zoom && mCache[i].x == x && mCache[i].y == tmsY)
            return &mCache[i];
    }
    return nullptr;
}

const MbtilesElevation::TileEntry *MbtilesElevation::loadTile(int zoom, int x, int tmsY)
{
    QByteArray blob;

    for (const QString &connName : qAsConst(mDbNames)) {
        QSqlDatabase db = QSqlDatabase::database(connName);
        if (!db.isOpen()) continue;

        QSqlQuery q(db);
        q.prepare("SELECT tile_data FROM tiles"
                  " WHERE zoom_level=:z AND tile_column=:x AND tile_row=:y");
        q.bindValue(":z", zoom);
        q.bindValue(":x", x);
        q.bindValue(":y", tmsY);

        if (q.exec() && q.first() && q.isValid()) {
            blob = q.value(0).toByteArray();
            break;
        }
    }

    if (blob.isEmpty()) return nullptr;

    QImage img = QImage::fromData(blob, "PNG");
    if (img.isNull() || img.width() != TILE_PX || img.height() != TILE_PX)
        return nullptr;

    if (img.format() != QImage::Format_ARGB32)
        img = img.convertToFormat(QImage::Format_ARGB32);

    TileEntry &entry = mCache[mNextEvict];
    entry.zoom = zoom;
    entry.x    = x;
    entry.y    = tmsY;

    for (int py = 0; py < TILE_PX; py++) {
        const QRgb *row = reinterpret_cast<const QRgb *>(img.constScanLine(py));
        for (int px = 0; px < TILE_PX; px++) {
            const QRgb  pixel = row[px];
            const quint8 r = quint8(qRed(pixel));
            const quint8 g = quint8(qGreen(pixel));
            const quint8 b = quint8(qBlue(pixel));

            if (qAlpha(pixel) == 0) {
                entry.elev[py * TILE_PX + px] = NO_DATA;
            } else {
                const quint32 v = quint32(r) * 65536u + quint32(g) * 256u + quint32(b);
                const int meters = int(std::lround(-10000.0 + v / 10.0));
                entry.elev[py * TILE_PX + px] = qint16(qBound(-10000, meters, 32000));
            }
        }
    }

    mNextEvict = (mNextEvict + 1) % CACHE_SLOTS;
    return &mCache[(mNextEvict + CACHE_SLOTS - 1) % CACHE_SLOTS];
}

const qint16 *MbtilesElevation::getElevationData(int mapZoom, int mapTileX, int mapTileY_xyz,
                                                   int &outStartX, int &outStartY, int &outSubSize)
// NOTE: callers that bridge threads must hold their own copy — this pointer is
// only stable until the next loadTile() evicts that cache slot.
{
    if (mDbNames.isEmpty()) return nullptr;

    int lookupZoom, lookupX, lookupY_xyz;

    if (mapZoom <= ZOOM_BEST) {
        lookupZoom   = mapZoom;
        lookupX      = mapTileX;
        lookupY_xyz  = mapTileY_xyz;
        outStartX    = 0;
        outStartY    = 0;
        outSubSize   = TILE_PX;
    } else {
        // Overzoom: use the parent tile at ZOOM_BEST and extract the relevant quadrant.
        const int diff  = mapZoom - ZOOM_BEST;
        lookupZoom  = ZOOM_BEST;
        lookupX     = mapTileX    >> diff;
        lookupY_xyz = mapTileY_xyz >> diff;
        outSubSize  = TILE_PX >> diff;
        outStartX   = (mapTileX    & ((1 << diff) - 1)) * outSubSize;
        outStartY   = (mapTileY_xyz & ((1 << diff) - 1)) * outSubSize;
    }

    const int tmsY = (1 << lookupZoom) - 1 - lookupY_xyz;

    const TileEntry *entry = findInCache(lookupZoom, lookupX, tmsY);
    if (!entry) entry = loadTile(lookupZoom, lookupX, tmsY);
    if (!entry) return nullptr;

    return entry->elev;
}

int MbtilesElevation::sampleAt(int zoom, double lat, double lon)
{
    const int xyzX = MapUtils::long2TileX(lon, zoom);
    const int xyzY = MapUtils::lat2TileY(lat, zoom);
    const int tmsY = (1 << zoom) - 1 - xyzY;

    const TileEntry *entry = findInCache(zoom, xyzX, tmsY);
    if (!entry) entry = loadTile(zoom, xyzX, tmsY);
    if (!entry) return -1000;

    const int px = MapUtils::long2TilePixelX(lon, zoom);
    const int py = MapUtils::lat2TilePixelY(lat, zoom);

    int best = -1000;
    for (int dy = 0; dy <= 1; dy++) {
        for (int dx = 0; dx <= 1; dx++) {
            const int nx = px + dx;
            const int ny = py + dy;
            if (nx >= TILE_PX || ny >= TILE_PX) continue;
            const qint16 v = entry->elev[ny * TILE_PX + nx];
            if (v != NO_DATA && int(v) > best)
                best = int(v);
        }
    }
    return best;
}

int MbtilesElevation::getElevation(Coord coord)
{
    if (!coord.isValid()) return -1000;
    QMutexLocker lock(&mMutex);

    const double lat = coord.getLat().toDouble();
    const double lon = coord.getLon().toDouble();

    for (int z = ZOOM_BEST; z >= ZOOM_MIN; z--) {
        const int result = sampleAt(z, lat, lon);
        if (result != -1000) return result;
    }
    return -1000;
}
