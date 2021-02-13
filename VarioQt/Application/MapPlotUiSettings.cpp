#include "MapPlotUiSettings.h"

#include <QSettings>

MapPlotUiSettings::MapPlotUiSettings()
{
    QSettings settings;
    mMapName = settings.value("navigation/MapName","AUTO").toString();
    mHighContrastMap = settings.value("navigation/HighContrastMap",false).toBool();
    mShowWoods = settings.value("navigation/ShowWoods",false).toBool();
}

QString MapPlotUiSettings::mapName() const
{
    return mMapName;
}

void MapPlotUiSettings::setMapName(const QString &mapName)
{
    mMapName = mapName;
    QSettings().setValue("navigation/MapName",mapName);
}

bool MapPlotUiSettings::highContrastMap() const
{
    return mHighContrastMap;
}

void MapPlotUiSettings::setHighContrastMap(bool highContrastMap)
{
    mHighContrastMap = highContrastMap;
    QSettings().setValue("navigation/HighContrastMap",highContrastMap);
}

bool MapPlotUiSettings::showWoods() const
{
    return mShowWoods;
}

void MapPlotUiSettings::setShowWoods(bool showWoods)
{
    mShowWoods = showWoods;
    QSettings().setValue("navigation/ShowWoods",showWoods);
}
