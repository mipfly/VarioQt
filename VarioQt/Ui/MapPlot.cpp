#include "MapPlot.h"

#include <QPainter>
#include <QDir>
#include <cmath>

#include "Maps/MapUtils.h"
#include "Avionics/AircraftManager.h"

#if defined(__ARM_NEON__) || defined(__ARM_NEON)
#  include <arm_neon.h>
#  define HAVE_NEON 1
#endif

#ifdef __ARMEL__
static const QString MAP_DIR = QStringLiteral("/mnt/mipfly/maps");
#else
static const QString MAP_DIR = QStringLiteral("/media/mipi/16D782E44921F5BE/MapWork/Romania");
#endif

// ---------------------------------------------------------------------------
// NEON-accelerated (or scalar fallback) min/max over an int16 buffer,
// skipping NO_DATA sentinel values.
// ---------------------------------------------------------------------------
static void findMinMax(const qint16 *data, int n, qint16 &minV, qint16 &maxV)
{
    minV =  32767;
    maxV = -32767;

#if defined(HAVE_NEON)
    const int16x8_t ND  = vdupq_n_s16(MbtilesElevation::NO_DATA);
    const int16x8_t BIG = vdupq_n_s16(32767);
    const int16x8_t SML = vdupq_n_s16(-32767);
    int16x8_t vmin = BIG;
    int16x8_t vmax = SML;

    int i = 0;
    for (; i + 8 <= n; i += 8) {
        int16x8_t v     = vld1q_s16(data + i);
        uint16x8_t isND = vceqq_s16(v, ND);
        vmin = vminq_s16(vmin, vbslq_s16(isND, BIG, v));
        vmax = vmaxq_s16(vmax, vbslq_s16(isND, SML, v));
    }

    // Horizontal reduction
    {
        int16x4_t m = vpmin_s16(vget_low_s16(vmin), vget_high_s16(vmin));
        m = vpmin_s16(m, m); m = vpmin_s16(m, m);
        minV = vget_lane_s16(m, 0);
    }
    {
        int16x4_t m = vpmax_s16(vget_low_s16(vmax), vget_high_s16(vmax));
        m = vpmax_s16(m, m); m = vpmax_s16(m, m);
        maxV = vget_lane_s16(m, 0);
    }

    for (; i < n; i++) {
        if (data[i] != MbtilesElevation::NO_DATA) {
            minV = qMin(minV, data[i]);
            maxV = qMax(maxV, data[i]);
        }
    }
#else
    for (int i = 0; i < n; i++) {
        if (data[i] != MbtilesElevation::NO_DATA) {
            minV = qMin(minV, data[i]);
            maxV = qMax(maxV, data[i]);
        }
    }
#endif
}

// ---------------------------------------------------------------------------

MapPlot::MapPlot(UiElementDescriptor uiDescriptor, QWidget *parent) : BasicUiElement(parent)
{
    mUiElementDescriptor = uiDescriptor;
    move(mUiElementDescriptor.possition);
    resize(uiDescriptor.with, mUiElementDescriptor.height);

    connect(&AircraftManager::instance().aircraft, &Aircraft::coordChanged, this, &MapPlot::setCenter);
    connect(&AircraftManager::instance().aircraft, &Aircraft::courseChanged, this, &MapPlot::setHeading);

    mapCenter = AircraftManager::instance().aircraft.coord();

    zoomLevel = mUiElementDescriptor.extra1.toInt();
    if (zoomLevel < 8)  zoomLevel = 8;
    if (zoomLevel > 12) zoomLevel = 12;
    openDatabase();

    startTimer(200);
    update();
}

void MapPlot::timerEvent(QTimerEvent *event)
{
    Q_UNUSED(event)
    update();
}

// ---------------------------------------------------------------------------
// buildDithered: loads elevation tiles for the 3×3 grid centred on
// (xTile, yTile), normalises [minElev…maxElev] → [0…255] using a
// NEON-accelerated min/max pass, then applies full Sierra-3 error-diffusion
// dithering.  Result stored in mDithered (768×768, Format_RGB32).
// mDithered pixel (0,0) = top-left of tile (xTile-1, yTile-1).
// ---------------------------------------------------------------------------
void MapPlot::buildDithered(int xTile, int yTile, int xOffset, int yOffset)
{
    static constexpr int GRID = 3;       // tiles per side
    static constexpr int SZ   = GRID * MbtilesElevation::TILE_PX;  // 768

    // --- 1. Fill elevation buffer ---
    QVector<qint16> elev(SZ * SZ, MbtilesElevation::NO_DATA);

    for (int dy = -1; dy <= 1; dy++) {
        for (int dx = -1; dx <= 1; dx++) {
            int osx, osy, osub;
            const qint16 *td = mElevation.getElevationData(
                zoomLevel, xTile + dx, yTile + dy, osx, osy, osub);
            if (!td) continue;

            const int scale = MbtilesElevation::TILE_PX / osub; // 1 for z≤11, 2 for z=12
            const int bx0 = (dx + 1) * MbtilesElevation::TILE_PX;
            const int by0 = (dy + 1) * MbtilesElevation::TILE_PX;

            for (int sy = 0; sy < osub; sy++) {
                for (int sx = 0; sx < osub; sx++) {
                    const qint16 v = td[(osy + sy) * MbtilesElevation::TILE_PX + (osx + sx)];
                    for (int ky = 0; ky < scale; ky++) {
                        const int by = by0 + sy * scale + ky;
                        if (by >= SZ) continue;
                        qint16 *row = elev.data() + by * SZ;
                        for (int kx = 0; kx < scale; kx++) {
                            const int bx = bx0 + sx * scale + kx;
                            if (bx < SZ) row[bx] = v;
                        }
                    }
                }
            }
        }
    }

    // --- 2. Min/max over the visible viewport only ---
    // The visible area in the 768×768 buffer starts at (256 - xOffset, 256 - yOffset).
    // Using only the visible pixels for normalisation maximises contrast for what
    // is actually on screen: the highest visible point → darkest black.
    const int vx0 = qBound(0, 256 - xOffset, SZ);
    const int vy0 = qBound(0, 256 - yOffset, SZ);
    const int vx1 = qBound(0, vx0 + width(),  SZ);
    const int vy1 = qBound(0, vy0 + height(), SZ);

    qint16 minE = 32767, maxE = -32767;
    for (int py = vy0; py < vy1; py++) {
        const qint16 *row = elev.constData() + py * SZ;
        for (int px = vx0; px < vx1; px++) {
            if (row[px] != MbtilesElevation::NO_DATA) {
                if (row[px] < minE) minE = row[px];
                if (row[px] > maxE) maxE = row[px];
            }
        }
    }

    const int irange = (maxE > minE) ? int(maxE - minE) : 1;

    // --- 3. Normalise using integer arithmetic (uint8 range), inverted so
    //        higher elevation → smaller value → more black dots (darker).
    //        Then widen to float for the error-diffusion accumulator. ---
    QVector<float> fbuf(SZ * SZ);
    for (int i = 0; i < SZ * SZ; i++) {
        if (elev[i] == MbtilesElevation::NO_DATA) {
            fbuf[i] = 255.0f;   // no data → white (no dots)
        } else {
            const int v = 255 - 255 * int(elev[i] - minE) / irange;
            fbuf[i] = float(qBound(0, v, 255));
        }
    }

    // --- 4. Sierra-3 error diffusion ---
    // Kernel (÷32):   . . X 5 3
    //             2 4 5 4 2
    //               2 3 2
    mDithered = QImage(SZ, SZ, QImage::Format_RGB32);

    for (int py = 0; py < SZ; py++) {
        QRgb *dstRow = reinterpret_cast<QRgb *>(mDithered.scanLine(py));
        for (int px = 0; px < SZ; px++) {
            const float v  = qBound(0.0f, fbuf[py * SZ + px], 255.0f);
            const bool white = v >= 128.0f;
            dstRow[px] = white ? 0xFFFFFFFF : 0xFF000000;

            const float err = v - (white ? 255.0f : 0.0f);
            if (err == 0.0f) continue;

#define SPR(ex, ey, w) \
    if ((unsigned)(ex) < (unsigned)SZ && (unsigned)(ey) < (unsigned)SZ) \
        fbuf[(ey)*SZ+(ex)] += err * (w) / 32.0f;

            SPR(px+1, py,   5.0f)
            SPR(px+2, py,   3.0f)
            SPR(px-2, py+1, 2.0f)
            SPR(px-1, py+1, 4.0f)
            SPR(px+0, py+1, 5.0f)
            SPR(px+1, py+1, 4.0f)
            SPR(px+2, py+1, 2.0f)
            SPR(px-1, py+2, 2.0f)
            SPR(px+0, py+2, 3.0f)
            SPR(px+1, py+2, 2.0f)
#undef SPR
        }
    }

    mDitheredXTile = xTile;
    mDitheredYTile = yTile;
}

// ---------------------------------------------------------------------------
// drawTile: composites one 256×256 raster PNG tile into mBackground via
// direct scanLine pixel writes (no QPainter involved — avoids compositing
// artefacts on the widget surface and guarantees white writes over black).
// Colour rules:
//   yellow (r>100, g>100, b<100)  → white  — clears terrain behind roads/POIs
//   dark (r,g,b all < threshold)  → black
//   green (r<10, g>100, b<10)     → dark green, only when showWoods is enabled
//   red (r>55, g<55, b<55)        → black, every other pixel (half-density)
//   blue (r<55, g<55, b>55)       → black, checkerboard
//   anything else                 → leave terrain pixel visible
// ---------------------------------------------------------------------------
void MapPlot::drawTile(const QImage &srcTile, int x, int y)
{
    if (srcTile.isNull() || mBackground.isNull()) return;

    const QImage tile  = srcTile.convertToFormat(QImage::Format_RGB888);
    const uchar *src   = tile.constBits();
    const int    bw    = mBackground.width();
    const int    bh    = mBackground.height();
    const bool   woods = mSettings.showWoods();

    for (int i = 0; i < 256; i++) {
        const int py = i + y;
        if (py < 0 || py >= bh) continue;
        QRgb *dst = reinterpret_cast<QRgb *>(mBackground.scanLine(py));

        for (int j = 0; j < 256; j++) {
            const int px = j + x;
            if (px < 0 || px >= bw) continue;

            const int   idx = (i * 256 + j) * 3;
            const uchar r   = src[idx], g = src[idx + 1], b = src[idx + 2];

            // Yellow: road / waterway / POI — erase terrain with white
            if (r > 100 && g > 100 && b < 100) {
                dst[px] = 0xFFFFFFFF;
                continue;
            }
            // Dark features: roads, labels, borders
            if (highContrast ? (r < 200 && g < 200 && b < 200)
                             : (r < 100 && g < 100 && b < 100)) {
                dst[px] = 0xFF000000;
                continue;
            }
            // Green: woodland canopy — black if woods enabled, else skip
            if (r < 10 && g > 100 && b < 10) {
                if (woods) dst[px] = 0xFF000000;
                continue;
            }
            // Red features: half-density B/W — write both halves to overwrite terrain
            if (r > 55 && g < 55 && b < 55) {
                dst[px] = (i % 2 == 0 || j % 2 == 0) ? 0xFF000000 : 0xFFFFFFFF;
                continue;
            }
            // Blue features: checkerboard B/W — write both halves to overwrite terrain
            if (r < 55 && g < 55 && b > 55) {
                dst[px] = ((i + j) % 2 == 0) ? 0xFF000000 : 0xFFFFFFFF;
                continue;
            }
            // else: leave terrain pixel as-is
        }
    }
}

// ---------------------------------------------------------------------------

void MapPlot::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event)

    const QString map = mSettings.mapName();
    if (map != mapNameSettings) {
        mapNameSettings = map;
        openDatabase();
    }

    QPainter painter(this);
    painter.fillRect(0, 0, width(), height(), Qt::white);

    if (!mapCenter.isValid()) return;

    const int xTile      = MapUtils::long2TileX(mapCenter.getLon().toDouble(), zoomLevel);
    const int yTile      = MapUtils::lat2TileY(mapCenter.getLat().toDouble(), zoomLevel);
    const int xTilePixel = MapUtils::long2TilePixelX(mapCenter.getLon().toDouble(), zoomLevel);
    const int yTilePixel = MapUtils::lat2TilePixelY(mapCenter.getLat().toDouble(), zoomLevel);
    const int xOffset    = width()  / 2 - xTilePixel;
    const int yOffset    = height() / 2 - yTilePixel;

    // Rebuild dithered elevation background when the tile position changes
    if (xTile != mDitheredXTile || yTile != mDitheredYTile)
        buildDithered(xTile, yTile, xOffset, yOffset);

    // Reload SQL raster tiles when the tile position changes
    if (xTile != loadedXTile || yTile != loadedYtile || !querySuccesfull) {
        querySuccesfull = true;

        auto load = [&](int dx, int dy) -> QImage {
            QByteArray d = getTileData(xTile + dx, yTile + dy);
            return (d.count() > 20) ? QImage::fromData(d, "PNG") : QImage();
        };

        tile1 = load(-1,-1); tile2 = load( 0,-1); tile3 = load(1,-1);
        tile4 = load(-1, 0); tile5 = load( 0, 0); tile6 = load(1, 0);
        tile7 = load(-1, 1); tile8 = load( 0, 1); tile9 = load(1, 1);

        loadedXTile = xTile;
        loadedYtile = yTile;
    }

    // --- Build off-screen composite, then blit once ---

    // 1. Start with the dithered terrain cropped to the widget viewport.
    //    mDithered pixel 256 = tile dx=0 left edge = widget pixel xOffset
    //    → widget pixel 0 lives at mDithered column (256 - xOffset).
    {
        const int cropX = qBound(0, 256 - xOffset, mDithered.width()  - width());
        const int cropY = qBound(0, 256 - yOffset, mDithered.height() - height());
        mBackground = mDithered.copy(cropX, cropY, width(), height())
                               .convertToFormat(QImage::Format_RGB32);
    }

    // 2. Composite each raster tile into mBackground via direct pixel writes.
    drawTile(tile1, xOffset - 256, yOffset - 256);
    drawTile(tile2, xOffset,       yOffset - 256);
    drawTile(tile3, xOffset + 256, yOffset - 256);
    drawTile(tile4, xOffset - 256, yOffset);
    drawTile(tile5, xOffset,       yOffset);
    drawTile(tile6, xOffset + 256, yOffset);
    drawTile(tile7, xOffset - 256, yOffset + 256);
    drawTile(tile8, xOffset,       yOffset + 256);
    drawTile(tile9, xOffset + 256, yOffset + 256);

    // 3. Single GPU blit to the widget.
    painter.drawImage(0, 0, mBackground);

    // Aircraft position arrow
    QPainter p2(this);
    const int _xc = width() / 2;
    const int _yc = height() / 2;

    const int h1 = 6, h2 = 2, h3 = 6, wd = 5;
    QPoint arrPts[] { {_xc, _yc-h1}, {_xc-wd, _yc+h3}, {_xc, _yc+h2}, {_xc+wd, _yc+h3} };

    const float angleRad = heading.value();
    for (QPoint &pt : arrPts) {
        const qreal ox = qreal(pt.x() - _xc);
        const qreal oy = qreal(pt.y() - _yc);
        pt.setX(int(ox * qCos(angleRad) - oy * qSin(angleRad)) + _xc);
        pt.setY(int(oy * qCos(angleRad) + ox * qSin(angleRad)) + _yc);
    }
    p2.setBrush(Qt::white);
    p2.drawEllipse(QPoint(_xc, _yc), 9, 9);
    p2.setPen(QPen(QBrush("black"), 2));
    p2.drawPolygon(arrPts, 4);

    if (gotFocus) {
        p2.fillRect(width() - 20, 10, 10, 10, Qt::black);
        p2.setPen(Qt::white);
        p2.drawText(width() - 18, 18, "F");
    }
}

// ---------------------------------------------------------------------------

QByteArray MapPlot::getTileData(int x, int y)
{
    QByteArray data;
    y = flipY(zoomLevel, y);

    foreach (const QString &mapNameToTry, mapNames) {
        QSqlDatabase databaseLoc = QSqlDatabase::database(mapNameToTry);
        if (!databaseLoc.isOpen()) continue;

        QSqlQuery query(databaseLoc);
        query.prepare("SELECT tile_data FROM raster_tiles"
                      " WHERE zoom_level = :zoom AND tile_column = :column AND tile_row = :row");
        query.bindValue(":zoom",   zoomLevel);
        query.bindValue(":column", x);
        query.bindValue(":row",    y);

        if (query.exec() && query.first() && query.isValid()) {
            mapName = mapNameToTry;
            return query.value(0).toByteArray();
        }
    }

    querySuccesfull = false;
    return data;
}

int MapPlot::flipY(int zoom, int y)
{
    return (1 << zoom) - 1 - y;
}

void MapPlot::openDatabase()
{
    QDir mapDir(MAP_DIR);
    if (mapNameSettings == "AUTO") {
        mapNames.clear();
        mapNames = mapDir.entryList(QStringList() << "*.mbtiles", QDir::Files);
    } else {
        mapNames.clear();
        mapNames.append(mapNameSettings + ".mbtiles");
    }

    foreach (const QString &file, mapNames) {
        const QString path = MAP_DIR + "/" + file;
        if (!QFileInfo::exists(path)) continue;
        if (QSqlDatabase::contains(file)) continue;  // already open
        QSqlDatabase db = QSqlDatabase::addDatabase("QSQLITE", file);
        db.setDatabaseName(path);
        if (db.open())
            qDebug() << "Map db opened:" << path;
        else
            qDebug() << "Map db failed:" << db.lastError().text();
    }
}

void MapPlot::setHeading(Angle h)  { heading   = h; }
void MapPlot::setCenter(Coord c)   { mapCenter = c; }

void MapPlot::focus()   { gotFocus = true;  update(); }
void MapPlot::unfocus() { gotFocus = false; update(); }

void MapPlot::shortPress(int btn)
{
    if (!gotFocus) return;
    if (btn == 1 && zoomLevel < 12) { zoomLevel++; loadedXTile = INT_MAX; mDitheredXTile = INT_MAX; update(); }
    if (btn == 2 && zoomLevel > 8)  { zoomLevel--; loadedXTile = INT_MAX; mDitheredXTile = INT_MAX; update(); }
}
