#include "AglHeightBox.h"

#include "Avionics/AircraftManager.h"
#include "NavigationUtils/ElevationManager.h"
#include <limits>

AglHeightBox::AglHeightBox(UiElementDescriptor uiDescriptor, QWidget *parent) : BasicHeightBox(uiDescriptor,parent)
{
    watchFlightSourceInvalidation();
    connect(&mRefreshTimer,&QTimer::timeout,this,&AglHeightBox::refreshTimerTick);
    mRefreshTimer.start(500);
    refreshTimerTick();
}

void AglHeightBox::refreshTimerTick()
{
    if (!(AircraftManager::instance().aircraft.available(FlightDataRouter::Field::Coordinate) && AircraftManager::instance().aircraft.gpsMslHeightAvailable())) { setValue("--"); return; }
    // Ground elevation comes from the map's terrain-RGB height layer (the
    // mbtiles), not the SRTM .hgt set — that data is not shipped on the device.
    int gndHeightAmsl = ElevationManager::instance().mbtiles.getElevation(AircraftManager::instance().aircraft.coord());
    if(gndHeightAmsl==-1000)
    {
        setValue("---");
        return;
    }
    const Aircraft &aircraft = AircraftManager::instance().aircraft;
    const float heightDiffMeters = aircraft.gpsHeight().toMeters() - gndHeightAmsl;
    if (aircraft.usingTypedCompatibility()
            && (double(heightDiffMeters) > std::numeric_limits<int>::max()
                || double(heightDiffMeters) < std::numeric_limits<int>::min())) {
        setValue("--"); return;
    }
    int heightDiff = heightDiffMeters;
    if(heightDiff < 25)
    {
        setValue("--");
        return;
    }
    else setHeight(Height::fromMeters(heightDiff));
}
