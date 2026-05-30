#ifndef MAPPLOT_H
#define MAPPLOT_H

#include <QtSql>
#include <QImage>
#include <QVector>

#include "Ui/Utils/UiElementDescriptor.h"
#include "Ui/BasicUiElement.h"
#include "NavigationUtils/Coord.h"
#include "NavigationUtils/MbtilesElevation.h"
#include "UnitsUtils/Degree.h"
#include "Application/MapPlotUiSettings.h"

class MapPlot : public BasicUiElement
{
    Q_OBJECT
public:
    MapPlot(UiElementDescriptor uiDescriptor, QWidget *parent);

protected:
    void timerEvent(QTimerEvent *event) Q_DECL_OVERRIDE;

private:
    UiElementDescriptor mUiElementDescriptor;

    MapPlotUiSettings mSettings;
    Coord mapCenter;
    Angle heading;
    QString mapName;
    QString mapNameSettings;
    int zoomLevel;

    void paintEvent(QPaintEvent *event) Q_DECL_OVERRIDE;

    // Tile SQL
    QByteArray getTileData(int x, int y);
    QSqlDatabase databaseGlobal;
    QStringList mapNames;
    int flipY(int zoom, int y);
    void openDatabase();

    // Cached raster tiles
    int loadedXTile = INT_MAX, loadedYtile = INT_MAX;
    QImage tile1, tile2, tile3, tile4, tile5, tile6, tile7, tile8, tile9;
    bool querySuccesfull = false;

    static constexpr int DITHER_PAD = 30;

    // Elevation + dithered background
    MbtilesElevation mElevation;
    QVector<qint16>  mElevBuf;   // 768×768 elevation cache; reloaded on tile change only
    int mElevXTile = INT_MAX, mElevYTile = INT_MAX;

    QImage mDithered;     // (W+2*PAD)×(H+2*PAD) B/W dithered terrain
    QImage mBackground;   // widget-sized off-screen composite (terrain + raster)
    int mDitheredXTile   = INT_MAX, mDitheredYTile   = INT_MAX;
    int mDitheredXOffset = 0,       mDitheredYOffset = 0;

    void buildDithered(int xTile, int yTile, int xOffset, int yOffset);
    void drawTile(const QImage &tile, int x, int y);

    bool gotFocus    = false;
    bool highContrast = false;

public slots:
    void setHeading(Angle h);
    void setCenter(Coord coord);
    void focus();
    void unfocus();
    void shortPress(int btn);
};

#endif // MAPPLOT_H
