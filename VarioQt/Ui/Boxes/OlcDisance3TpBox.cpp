#include "OlcDisance3TpBox.h"
#include "Avionics/AircraftManager.h"
#include "LK8000OLC/OlcManager.h"

OlcDistance3TpBox::OlcDistance3TpBox(UiElementDescriptor uiDescriptor, QWidget *parent) : BasicDistanceBox(uiDescriptor,parent)
{
    watchFlightSourceInvalidation();
    connect(&mRefreshTimer,&QTimer::timeout,this,&OlcDistance3TpBox::refreshTimerTick);
    mRefreshTimer.start(500);
    refreshTimerTick();
}

void OlcDistance3TpBox::refreshTimerTick()
{
    if (!OlcManager::instance().olc.resultAvailable(CContestMgr::TYPE_FAI_3_TPS)) { setValue("--"); return; }
    if(AircraftManager::instance().flying())
    {
        Distance dist = Distance::fromMeters(OlcManager::instance().olc.getOptimisedDist(CContestMgr::TYPE_FAI_3_TPS));
        setDistance(dist);
    }
    else
    {
        setValue("--");
    }
}
