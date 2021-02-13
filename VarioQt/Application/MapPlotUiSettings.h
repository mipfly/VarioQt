#ifndef MAPPLOTUISETTINGS_H
#define MAPPLOTUISETTINGS_H

#include "QString"

class MapPlotUiSettings
{
public:
    MapPlotUiSettings();

    QString mapName() const;
    void setMapName(const QString &mapName);

    bool highContrastMap() const;
    void setHighContrastMap(bool highContrastMap);

    bool showWoods() const;
    void setShowWoods(bool showWoods);

private:
    QString mMapName;
    bool mHighContrastMap;
    bool mShowWoods;
};

#endif // MAPPLOTUISETTINGS_H
