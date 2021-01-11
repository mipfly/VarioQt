#include "MslHeightBox.h"

#include "Avionics/AircraftManager.h"

MslHeightBox::MslHeightBox(UiElementDescriptor uiDescriptor, QWidget *parent) : BasicHeightBox(uiDescriptor,parent)
{
    connect(&mRefreshTimer,&QTimer::timeout,this,&MslHeightBox::refreshTimerTick);
    mRefreshTimer.start(500);
    refreshTimerTick();
}

void MslHeightBox::refreshTimerTick()
{
    setHeight(AircraftManager::instance().aircraft.mslHeight());
}
