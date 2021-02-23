#include "TaskGoalGlideBox.h"

#include <QString>
#include <QTimer>

#include "NavigationWaypoint/TaskManager.h"

TaskGoalGlideBox::TaskGoalGlideBox(UiElementDescriptor uiDescriptor,QWidget *parent = nullptr) : MagicBox(uiDescriptor,parent)
{
    connect(&mRefreshTimer,&QTimer::timeout,this,&TaskGoalGlideBox::refreshTimerTick);
    mRefreshTimer.start(500);
    refreshTimerTick();
}

void TaskGoalGlideBox::refreshTimerTick()
{
    float glide = TaskManager::instance().task.getGlideGoal();
    if(glide < 100 && glide > 0)
        setValue(QString::number(glide,'f',1));
    else setValue("--");
}
