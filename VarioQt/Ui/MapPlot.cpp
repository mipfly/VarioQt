#include "Ui/Utils/ButtonHints.h"
#include "Ui/Utils/BoxColourScheme.h"
#include "MapPlot.h"

#include <QPainter>
#include <QDir>
#include <QElapsedTimer>
#include <cmath>

#include "Maps/MapUtils.h"
#include "Avionics/AircraftManager.h"

#if defined(__ARM_NEON__) || defined(__ARM_NEON)
#include <arm_neon.h>
#define HAVE_NEON 1
#endif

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

// ---------------------------------------------------------------------------
// NEON-accelerated (or scalar fallback) min/max over an int16 buffer,
// skipping NO_DATA sentinel values.
// ---------------------------------------------------------------------------
static void findMinMax(const qint16 *data, int n, qint16 &minV, qint16 &maxV)
{
    minV = 32767;
    maxV = -32767;

#if defined(HAVE_NEON)
    const int16x8_t ND = vdupq_n_s16(MbtilesElevation::NO_DATA);
    const int16x8_t BIG = vdupq_n_s16(32767);
    const int16x8_t SML = vdupq_n_s16(-32767);
    int16x8_t vmin = BIG;
    int16x8_t vmax = SML;

    int i = 0;
    for (; i + 8 <= n; i += 8)
    {
        int16x8_t v = vld1q_s16(data + i);
        uint16x8_t isND = vceqq_s16(v, ND);
        vmin = vminq_s16(vmin, vbslq_s16(isND, BIG, v));
        vmax = vmaxq_s16(vmax, vbslq_s16(isND, SML, v));
    }

    // Horizontal reduction
    {
        int16x4_t m = vpmin_s16(vget_low_s16(vmin), vget_high_s16(vmin));
        m = vpmin_s16(m, m);
        m = vpmin_s16(m, m);
        minV = vget_lane_s16(m, 0);
    }
    {
        int16x4_t m = vpmax_s16(vget_low_s16(vmax), vget_high_s16(vmax));
        m = vpmax_s16(m, m);
        m = vpmax_s16(m, m);
        maxV = vget_lane_s16(m, 0);
    }

    for (; i < n; i++)
    {
        if (data[i] != MbtilesElevation::NO_DATA)
        {
            minV = qMin(minV, data[i]);
            maxV = qMax(maxV, data[i]);
        }
    }
#else
    for (int i = 0; i < n; i++)
    {
        if (data[i] != MbtilesElevation::NO_DATA)
        {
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
    connect(&FlightDataRouter::instance(), &FlightDataRouter::sourceFieldUnavailable,
            this, [this](int) { update(); });

    mapCenter = AircraftManager::instance().aircraft.coord();

    zoomLevel = mUiElementDescriptor.extra1.toInt();
    if (zoomLevel < 8)
        zoomLevel = 8;
    if (zoomLevel > 12)
        zoomLevel = 12;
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
    static constexpr int SZ = 3 * MbtilesElevation::TILE_PX; // 768

    QElapsedTimer t;
    t.start();

    // --- 1. Reload the 768×768 elevation buffer only when the tile grid changes ---
    if (xTile != mElevXTile || yTile != mElevYTile)
    {
        mElevBuf.fill(MbtilesElevation::NO_DATA, SZ * SZ);

        for (int dy = -1; dy <= 1; dy++)
        {
            for (int dx = -1; dx <= 1; dx++)
            {
                int osx, osy, osub;
                const qint16 *td = mElevation.getElevationData(
                    zoomLevel, xTile + dx, yTile + dy, osx, osy, osub);
                if (!td)
                    continue;

                const int scale = MbtilesElevation::TILE_PX / osub;
                const int bx0 = (dx + 1) * MbtilesElevation::TILE_PX;
                const int by0 = (dy + 1) * MbtilesElevation::TILE_PX;

                for (int sy = 0; sy < osub; sy++)
                {
                    for (int sx = 0; sx < osub; sx++)
                    {
                        const qint16 v = td[(osy + sy) * MbtilesElevation::TILE_PX + (osx + sx)];
                        for (int ky = 0; ky < scale; ky++)
                        {
                            const int by = by0 + sy * scale + ky;
                            if (by >= SZ)
                                continue;
                            qint16 *row = mElevBuf.data() + by * SZ;
                            for (int kx = 0; kx < scale; kx++)
                            {
                                const int bx = bx0 + sx * scale + kx;
                                if (bx < SZ)
                                    row[bx] = v;
                            }
                        }
                    }
                }
            }
        }
        mElevXTile = xTile;
        mElevYTile = yTile;
        qDebug() << "  elev load:" << t.elapsed() << "ms";
        t.restart();
    }

    // Viewport top-left in the 768×768 buffer:
    // tile dx=0 column 0 sits at mElevBuf column 256; at widget pixel xOffset.
    // Padded viewport starts DITHER_PAD pixels before the widget origin.
    const int BW = width() + 2 * DITHER_PAD;
    const int BH = height() + 2 * DITHER_PAD;
    const int gx0 = 256 - xOffset - DITHER_PAD;
    const int gy0 = 256 - yOffset - DITHER_PAD;

    // --- 2. Min/max over padded viewport region of the cached buffer ---
    qint16 minE = 32767, maxE = -32767;
    for (int by = 0; by < BH; by++)
    {
        const int gy = gy0 + by;
        if (gy < 0 || gy >= SZ)
            continue;
        const qint16 *row = mElevBuf.constData() + gy * SZ;
        for (int bx = 0; bx < BW; bx++)
        {
            const int gx = gx0 + bx;
            if (gx < 0 || gx >= SZ)
                continue;
            const qint16 v = row[gx];
            // Skip NO_DATA and sea/ocean pixels (Mapbox encodes open water as
            // rgb(0,0,0) with alpha=255, decoding to exactly -10000 m).
            if (v != MbtilesElevation::NO_DATA && v > 0)
            {
                if (v < minE)
                    minE = v;
                if (v > maxE)
                    maxE = v;
            }
        }
    }
    qDebug() << "  minmax:" << t.elapsed() << "ms  range" << minE << "-" << maxE;
    t.restart();

    // --- 3. Normalise into float dithering buffer, reading from cached elevation ---
    const float invRange = 255.0f / float(maxE > minE ? maxE - minE : 1);
    const float minEf = float(minE);

    QVector<float> fbuf(BW * BH);
    for (int by = 0; by < BH; by++)
    {
        const int gy = gy0 + by;
        for (int bx = 0; bx < BW; bx++)
        {
            const int gx = gx0 + bx;
            qint16 ev = MbtilesElevation::NO_DATA;
            if (gx >= 0 && gx < SZ && gy >= 0 && gy < SZ)
                ev = mElevBuf[gy * SZ + gx];
            fbuf[by * BW + bx] = (ev == MbtilesElevation::NO_DATA || ev <= 0)
                                     ? 255.0f   // no data or sea/ocean → white (no dots)
                                     : qBound(0.0f, 255.0f - (float(ev) - minEf) * invRange, 255.0f);
        }
    }
    qDebug() << "  normalise:" << t.elapsed() << "ms";
    t.restart();

    // --- 4. Floyd-Steinberg dithering ---
    mDithered = QImage(BW, BH, QImage::Format_RGB32);

    for (int py = 0; py < BH; py++)
    {
        QRgb *dstRow = reinterpret_cast<QRgb *>(mDithered.scanLine(py));
        float *cur = fbuf.data() + py * BW;
        float *nxt = (py + 1 < BH) ? cur + BW : nullptr;

        for (int px = 0; px < BW; px++)
        {
            const float v = qBound(0.0f, cur[px], 255.0f);
            const bool white = v >= 128.0f;
            dstRow[px] = white ? 0xFFFFFFFF : 0xFF000000;

            const float err = v - (white ? 255.0f : 0.0f);
            if (err == 0.0f)
                continue;

            if (px + 1 < BW)
                cur[px + 1] += err * (7.0f / 16.0f);
            if (nxt)
            {
                if (px > 0)
                    nxt[px - 1] += err * (3.0f / 16.0f);
                nxt[px] += err * (5.0f / 16.0f);
                if (px + 1 < BW)
                    nxt[px + 1] += err * (1.0f / 16.0f);
            }
        }
    }
    qDebug() << "  dither:" << t.elapsed() << "ms";

    mDitheredXTile = xTile;
    mDitheredYTile = yTile;
    mDitheredXOffset = xOffset;
    mDitheredYOffset = yOffset;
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
    if (srcTile.isNull() || mBackground.isNull())
        return;

    const QImage tile = srcTile.convertToFormat(QImage::Format_RGB888);
    const uchar *src = tile.constBits();
    const int bw = mBackground.width();
    const int bh = mBackground.height();
    const bool woods = mSettings.showWoods();

    for (int i = 0; i < 256; i++)
    {
        const int py = i + y;
        if (py < 0 || py >= bh)
            continue;
        QRgb *dst = reinterpret_cast<QRgb *>(mBackground.scanLine(py));

        for (int j = 0; j < 256; j++)
        {
            const int px = j + x;
            if (px < 0 || px >= bw)
                continue;

            const int idx = (i * 256 + j) * 3;
            const uchar r = src[idx], g = src[idx + 1], b = src[idx + 2];

            // Yellow: road / waterway / POI — erase terrain with white
            if (r > 100 && g > 100 && b < 100)
            {
                dst[px] = 0xFFFFFFFF;
                continue;
            }
            // Dark features: roads, labels, borders
            if (highContrast ? (r < 200 && g < 200 && b < 200)
                             : (r < 100 && g < 100 && b < 100))
            {
                dst[px] = 0xFF000000;
                continue;
            }
            // Green: woodland canopy — black if woods enabled, else skip
            if (r < 10 && g > 100 && b < 10)
            {
                if (woods)
                    dst[px] = 0xFF000000;
                continue;
            }
            // Red features: half-density B/W — write both halves to overwrite terrain
            if (r > 55 && g < 55 && b < 55)
            {
                dst[px] = (i % 2 == 0 || j % 2 == 0) ? 0xFF000000 : 0xFFFFFFFF;
                continue;
            }
            // Blue features: checkerboard B/W — write both halves to overwrite terrain
            if (r < 55 && g < 55 && b > 55)
            {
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
    if (map != mapNameSettings)
    {
        mapNameSettings = map;
        openDatabase();
    }

    QPainter painter(this);
    painter.fillRect(0, 0, width(), height(), Qt::white);

    const Aircraft &aircraft = AircraftManager::instance().aircraft;
    if (aircraft.usingTypedCompatibility() || !mapCenter.isValid()
            || (aircraft.sourceStateWasReset() && !aircraft.available(FlightDataRouter::Field::Coordinate)))
        return;

    const int xTile = MapUtils::long2TileX(mapCenter.getLon().toDouble(), zoomLevel);
    const int yTile = MapUtils::lat2TileY(mapCenter.getLat().toDouble(), zoomLevel);
    const int xTilePixel = MapUtils::long2TilePixelX(mapCenter.getLon().toDouble(), zoomLevel);
    const int yTilePixel = MapUtils::lat2TilePixelY(mapCenter.getLat().toDouble(), zoomLevel);
    const int xOffset = width() / 2 - xTilePixel;
    const int yOffset = height() / 2 - yTilePixel;

    QElapsedTimer t;
    t.start();

    // Rebuild when tile changes OR when scroll has consumed the padding border.
    // mDithered was built for (mDitheredXOffset, mDitheredYOffset); the 30-px
    // border is exhausted once the aircraft has moved ≥ DITHER_PAD pixels.
    const int dxOff = xOffset - mDitheredXOffset;
    const int dyOff = yOffset - mDitheredYOffset;
    if (xTile != mDitheredXTile || yTile != mDitheredYTile || qAbs(dxOff) >= DITHER_PAD || qAbs(dyOff) >= DITHER_PAD)
    {
        buildDithered(xTile, yTile, xOffset, yOffset);
        qDebug() << "buildDithered:" << t.elapsed() << "ms";
        t.restart();
    }

    // Reload SQL raster tiles when the tile position changes
    if (xTile != loadedXTile || yTile != loadedYtile || !querySuccesfull)
    {
        querySuccesfull = true;

        auto load = [&](int dx, int dy) -> QImage
        {
            QByteArray d = getTileData(xTile + dx, yTile + dy);
            return (d.count() > 20) ? QImage::fromData(d, "PNG") : QImage();
        };

        tile1 = load(-1, -1);
        tile2 = load(0, -1);
        tile3 = load(1, -1);
        tile4 = load(-1, 0);
        tile5 = load(0, 0);
        tile6 = load(1, 0);
        tile7 = load(-1, 1);
        tile8 = load(0, 1);
        tile9 = load(1, 1);

        loadedXTile = xTile;
        loadedYtile = yTile;
        qDebug() << "load 9 raster tiles:" << t.elapsed() << "ms";
        t.restart();
    }

    // --- Build off-screen composite, then blit once ---

    // 1. Crop mDithered to the current widget viewport.
    //    mDithered was built centred on (mDitheredXOffset, mDitheredYOffset);
    //    its pixel (DITHER_PAD, DITHER_PAD) was widget pixel (0,0) at build time.
    //    If the view has scrolled (sdx, sdy) pixels since the build, the new
    //    widget origin is at mDithered pixel (DITHER_PAD + sdx, DITHER_PAD + sdy).
    {
        const int sdx = xOffset - mDitheredXOffset;
        const int sdy = yOffset - mDitheredYOffset;
        // Invert the scroll delta: as yOffset grows the map scrolls down, so we
        // read from a higher (smaller y) position in the padded dither buffer.
        const int cropX = qBound(0, DITHER_PAD - sdx, mDithered.width() - width());
        const int cropY = qBound(0, DITHER_PAD - sdy, mDithered.height() - height());
        mBackground = mDithered.copy(cropX, cropY, width(), height())
                          .convertToFormat(QImage::Format_RGB32);
    }
    qDebug() << "crop+convert:" << t.elapsed() << "ms";
    t.restart();

    // 2. Composite each raster tile into mBackground via direct pixel writes.
    drawTile(tile1, xOffset - 256, yOffset - 256);
    drawTile(tile2, xOffset, yOffset - 256);
    drawTile(tile3, xOffset + 256, yOffset - 256);
    drawTile(tile4, xOffset - 256, yOffset);
    drawTile(tile5, xOffset, yOffset);
    drawTile(tile6, xOffset + 256, yOffset);
    drawTile(tile7, xOffset - 256, yOffset + 256);
    drawTile(tile8, xOffset, yOffset + 256);
    drawTile(tile9, xOffset + 256, yOffset + 256);
    qDebug() << "drawTile x9:" << t.elapsed() << "ms";
    t.restart();

    // 3. Single GPU blit to the widget.
    painter.drawImage(0, 0, mBackground);
    qDebug() << "blit:" << t.elapsed() << "ms";

    // Aircraft position arrow
    // No heading arrow without a current fix; the map stays at the last position.
    if (aircraft.flightDataRouter() && !aircraft.flightDataRouter()->available(FlightDataRouter::Field::Fix)) return;
    if (aircraft.sourceStateWasReset() && !aircraft.available(FlightDataRouter::Field::Course)) return;
    QPainter p2(this);
    const int _xc = width() / 2;
    const int _yc = height() / 2;

    const int h1 = 6, h2 = 2, h3 = 6, wd = 5;
    QPoint arrPts[]{{_xc, _yc - h1}, {_xc - wd, _yc + h3}, {_xc, _yc + h2}, {_xc + wd, _yc + h3}};

    const float angleRad = heading.value();
    for (QPoint &pt : arrPts)
    {
        const qreal ox = qreal(pt.x() - _xc);
        const qreal oy = qreal(pt.y() - _yc);
        pt.setX(int(ox * qCos(angleRad) - oy * qSin(angleRad)) + _xc);
        pt.setY(int(oy * qCos(angleRad) + ox * qSin(angleRad)) + _yc);
    }
    const QColor gliderCol = BoxColours::resolveIndicatorColor(
        mUiElementDescriptor.gliderColor, mUiElementDescriptor.colourPanel, mUiElementDescriptor.colorMode);
    p2.setBrush(Qt::white);
    p2.drawEllipse(QPoint(_xc, _yc), 9, 9);
    p2.setPen(QPen(gliderCol, 2));
    p2.drawPolygon(arrPts, 4);

    // In zoom mode the two buttons that change the scale label themselves,
    // against the edge of the case they sit on.
    if (gotFocus)
        ButtonHints::drawZoomHints(this, p2);
}

// ---------------------------------------------------------------------------

QByteArray MapPlot::getTileData(int x, int y)
{
    QByteArray data;
    y = flipY(zoomLevel, y);

    foreach (const QString &mapNameToTry, mapNames)
    {
        QSqlDatabase databaseLoc = QSqlDatabase::database(mapNameToTry);
        if (!databaseLoc.isOpen())
            continue;

        QSqlQuery query(databaseLoc);
        query.prepare("SELECT tile_data FROM raster_tiles"
                      " WHERE zoom_level = :zoom AND tile_column = :column AND tile_row = :row");
        query.bindValue(":zoom", zoomLevel);
        query.bindValue(":column", x);
        query.bindValue(":row", y);

        if (query.exec() && query.first() && query.isValid())
        {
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
    if (mapNameSettings == "AUTO")
    {
        mapNames.clear();
        mapNames = mapDir.entryList(QStringList() << "*.mbtiles", QDir::Files);
    }
    else
    {
        mapNames.clear();
        mapNames.append(mapNameSettings + ".mbtiles");
    }

    foreach (const QString &file, mapNames)
    {
        const QString path = MAP_DIR + "/" + file;
        if (!QFileInfo::exists(path))
            continue;
        if (QSqlDatabase::contains(file))
            continue; // already open
        QSqlDatabase db = QSqlDatabase::addDatabase("QSQLITE", file);
        db.setDatabaseName(path);
        if (db.open())
            qDebug() << "Map db opened:" << path;
        else
            qDebug() << "Map db failed:" << db.lastError().text();
    }
}

void MapPlot::setHeading(Angle h) { heading = h; }
void MapPlot::setCenter(Coord c) { mapCenter = c; }

void MapPlot::focus()
{
    gotFocus = true;
    update();
}
void MapPlot::unfocus()
{
    gotFocus = false;
    update();
}

void MapPlot::shortPress(int btn)
{
    if (!gotFocus)
        return;
    if (btn == 1 && zoomLevel < 12)
    {
        zoomLevel++;
        loadedXTile = INT_MAX;
        mDitheredXTile = INT_MAX;
        update();
    }
    if (btn == 2 && zoomLevel > 8)
    {
        zoomLevel--;
        loadedXTile = INT_MAX;
        mDitheredXTile = INT_MAX;
        update();
    }
}
