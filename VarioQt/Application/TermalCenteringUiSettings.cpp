#include "TermalCenteringUiSettings.h"
#include <QSettings>

TermalCenteringUiSettings::TermalCenteringUiSettings()
{
    QSettings settings;
    mPathMarkerSize = settings.value("TermalCenteringUiSettings/PathMarkerSize",1).toInt();
    mApperance = settings.value("TermalCenteringUiSettings/Apperance",0).toInt();
    mPointDrawPostscale = settings.value("TermalCenteringUiSettings/PointDrawPostscale",1).toInt();
    mPathLengthSeconds = settings.value("TermalCenteringUiSettings/PathLengthSeconds",60).toInt();;
}

int TermalCenteringUiSettings::pathMarkerSize() const
{
    return mPathMarkerSize;
}

void TermalCenteringUiSettings::setPathMarkerSize(int pathMarkerSize)
{
    mPathMarkerSize = pathMarkerSize;
    QSettings().setValue("TermalCenteringUiSettings/PathMarkerSize",pathMarkerSize);
}

int TermalCenteringUiSettings::apperance() const
{
    return mApperance;
}

void TermalCenteringUiSettings::setApperance(int apperance)
{
    mApperance = apperance;
    QSettings().setValue("TermalCenteringUiSettings/Apperance",apperance);
}

int TermalCenteringUiSettings::pointDrawPostscale() const
{
    return mPointDrawPostscale;
}

void TermalCenteringUiSettings::setPointDrawPostscale(int pointDrawPostscale)
{
    mPointDrawPostscale = pointDrawPostscale;
    QSettings().setValue("TermalCenteringUiSettings/PointDrawPostscale",pointDrawPostscale);
}

int TermalCenteringUiSettings::pathLengthSeconds() const
{
    return mPathLengthSeconds;
}

void TermalCenteringUiSettings::setPathLengthSeconds(int pathLengthSeconds)
{
    mPathLengthSeconds = pathLengthSeconds;
    QSettings().setValue("TermalCenteringUiSettings/PathLengthSeconds",pathLengthSeconds);
}
