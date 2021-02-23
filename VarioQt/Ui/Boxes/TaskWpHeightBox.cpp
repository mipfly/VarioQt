#include "TaskWpHeightBox.h"

#include "NavigationWaypoint/TaskManager.h"

TaskWpHeightBox::TaskWpHeightBox(UiElementDescriptor uiDescriptor, QWidget *parent) : BasicHeightBox(uiDescriptor,parent)
{
    connect(&mRefreshTimer,&QTimer::timeout,this,&TaskWpHeightBox::refreshTimerTick);
    mRefreshTimer.start(500);
    refreshTimerTick();
}

void TaskWpHeightBox::refreshTimerTick()
{
    setHeight(Height::fromMeters(TaskManager::instance().task.getHeightWp()));
}
