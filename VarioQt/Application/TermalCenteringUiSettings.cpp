#include "TermalCenteringUiSettings.h"
#include "Application/VarioQSettings.h"

TermalCenteringUiSettings::TermalCenteringUiSettings()
{
    VarioQSettings settings;
    mPathMarkerSize = settings.value("TermalCenteringUiSettings/PathMarkerSize",1).toInt();
    mApperance = settings.value("TermalCenteringUiSettings/Apperance",0).toInt();
    mPointDrawPostscale = settings.value("TermalCenteringUiSettings/PointDrawPostscale",1).toInt();
    mPathLengthSeconds = settings.value("TermalCenteringUiSettings/PathLengthSeconds",60).toInt();;
    mWindCompensation = settings.value("TermalCenteringUiSettings/WindCompensation",false).toBool();
}

int TermalCenteringUiSettings::pathMarkerSize() const
{
    return mPathMarkerSize;
}

void TermalCenteringUiSettings::setPathMarkerSize(int pathMarkerSize)
{
    mPathMarkerSize = pathMarkerSize;
    VarioQSettings().setValue("TermalCenteringUiSettings/PathMarkerSize",pathMarkerSize);
}

int TermalCenteringUiSettings::apperance() const
{
    return mApperance;
}

void TermalCenteringUiSettings::setApperance(int apperance)
{
    mApperance = apperance;
    VarioQSettings().setValue("TermalCenteringUiSettings/Apperance",apperance);
}

int TermalCenteringUiSettings::pointDrawPostscale() const
{
    return mPointDrawPostscale;
}

void TermalCenteringUiSettings::setPointDrawPostscale(int pointDrawPostscale)
{
    mPointDrawPostscale = pointDrawPostscale;
    VarioQSettings().setValue("TermalCenteringUiSettings/PointDrawPostscale",pointDrawPostscale);
}

int TermalCenteringUiSettings::pathLengthSeconds() const
{
    return mPathLengthSeconds;
}

void TermalCenteringUiSettings::setPathLengthSeconds(int pathLengthSeconds)
{
    mPathLengthSeconds = pathLengthSeconds;
    VarioQSettings().setValue("TermalCenteringUiSettings/PathLengthSeconds",pathLengthSeconds);
}

bool TermalCenteringUiSettings::windCompensation() const
{
    return mWindCompensation;
}

void TermalCenteringUiSettings::setWindCompensation(bool windCompensation)
{
    mWindCompensation = windCompensation;
    VarioQSettings().setValue("TermalCenteringUiSettings/WindCompensation",windCompensation);
}
