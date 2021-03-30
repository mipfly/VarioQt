#include "MapPlotUiSettings.h"

#include "Application/VarioQSettings.h"

MapPlotUiSettings::MapPlotUiSettings()
{
    VarioQSettings settings;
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
    VarioQSettings().setValue("navigation/MapName",mapName);
}

bool MapPlotUiSettings::highContrastMap() const
{
    return mHighContrastMap;
}

void MapPlotUiSettings::setHighContrastMap(bool highContrastMap)
{
    mHighContrastMap = highContrastMap;
    VarioQSettings().setValue("navigation/HighContrastMap",highContrastMap);
}

bool MapPlotUiSettings::showWoods() const
{
    return mShowWoods;
}

void MapPlotUiSettings::setShowWoods(bool showWoods)
{
    mShowWoods = showWoods;
    VarioQSettings().setValue("navigation/ShowWoods",showWoods);
}
