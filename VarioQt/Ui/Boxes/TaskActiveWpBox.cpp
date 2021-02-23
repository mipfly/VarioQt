#include "TaskActiveWpBox.h"

#include <QString>
#include <QTimer>

#include "NavigationWaypoint/TaskManager.h"

TaskActiveWpBox::TaskActiveWpBox(UiElementDescriptor uiDescriptor,QWidget *parent = nullptr) : MagicBox(uiDescriptor,parent)
{
    connect(&mRefreshTimer,&QTimer::timeout,this,&TaskActiveWpBox::refreshTimerTick);
    mRefreshTimer.start(500);
    refreshTimerTick();
}

void TaskActiveWpBox::refreshTimerTick()
{
    QString wpName = TaskManager::instance().task.getNextWpName();
    if(wpName =="")
        setValue("--");
    else
        setValue(wpName);
}
