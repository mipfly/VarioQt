#include "TaskGoalHeightBox.h"

#include "NavigationWaypoint/TaskManager.h"

TaskGoalHeightBox::TaskGoalHeightBox(UiElementDescriptor uiDescriptor, QWidget *parent) : BasicHeightBox(uiDescriptor,parent)
{
    connect(&mRefreshTimer,&QTimer::timeout,this,&TaskGoalHeightBox::refreshTimerTick);
    mRefreshTimer.start(500);
    refreshTimerTick();
}

void TaskGoalHeightBox::refreshTimerTick()
{
    setHeight(Height::fromMeters(TaskManager::instance().task.getHeightGoal()));
}
