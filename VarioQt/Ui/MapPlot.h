#ifndef MAPPLOT_H
#define MAPPLOT_H

#include <QtSql>

#include "Ui/Utils/UiElementDescriptor.h"
#include "Ui/BasicUiElement.h"
#include "NavigationUtils/Coord.h"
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
    void drawTile(QImage tile, int x, int y);
    QByteArray getTileData(int x, int y);
    QSqlDatabase databaseGlobal;
    QStringList mapNames;
    int flipY(int zoom, int y);
    int loadedXTile,loadedYtile;
    QImage tile1, tile2, tile3, tile4, tile5, tile6, tile7, tile8, tile9;
    bool gotFocus = false;
    bool querySuccesfull = false;
    bool highContrast = false;
    void openDatabase();

public slots:
    void setHeading(Angle h);
    void setCenter(Coord coord);
    void focus();
    void unfocus();
    void shortPress(int btn);
};

#endif // MAPPLOT_H
