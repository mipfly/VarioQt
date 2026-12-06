#include "CurrentTimeBox.h"

#include "Hardware/TimeManager.h"
#ifdef VARIOQT_DESKTOP
#include "Desktop/DesktopSimClock.h"
#endif

CurrentTimeBox::CurrentTimeBox(UiElementDescriptor uiDescriptor, QWidget *parent) : BasicTimeBox(uiDescriptor,parent)
{
    connect(&mRefreshTimer,&QTimer::timeout,this,&CurrentTimeBox::refreshTimerTick);
    mRefreshTimer.start(500);
    refreshTimerTick();
}

void CurrentTimeBox::refreshTimerTick()
{
    if(TimeManager::instance().timeSet())
    {
#ifdef VARIOQT_DESKTOP
        if (DesktopSimClock::instance().isActive()) {
            setTime(DesktopSimClock::instance().currentLocalTime());
            return;
        }
#endif
        setTime(QTime::currentTime());
    }
    else
    {
        setTime(QTime());
    }
}
