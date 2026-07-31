#include "AglHeightBox.h"

#include "Avionics/AircraftManager.h"
#include "NavigationUtils/ElevationManager.h"

AglHeightBox::AglHeightBox(UiElementDescriptor uiDescriptor, QWidget *parent) : BasicHeightBox(uiDescriptor,parent)
{
    connect(&mRefreshTimer,&QTimer::timeout,this,&AglHeightBox::refreshTimerTick);
    mRefreshTimer.start(500);
    refreshTimerTick();
}

void AglHeightBox::refreshTimerTick()
{
    // Ground elevation comes from the map's terrain-RGB height layer (the
    // mbtiles), not the SRTM .hgt set — that data is not shipped on the device.
    int gndHeightAmsl = ElevationManager::instance().mbtiles.getElevation(AircraftManager::instance().aircraft.coord());
    if(gndHeightAmsl==-1000)
    {
        setValue("---");
        return;
    }
    int heightDiff = AircraftManager::instance().aircraft.gpsHeight().toMeters() - gndHeightAmsl;
    if(heightDiff < 25)
    {
        setValue("--");
        return;
    }
    else setHeight(Height::fromMeters(heightDiff));
}
