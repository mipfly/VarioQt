#include "TaskWpGlideBox.h"

#include <QString>
#include <QTimer>

#include "NavigationWaypoint/TaskManager.h"

TaskWpGlideBox::TaskWpGlideBox(UiElementDescriptor uiDescriptor,QWidget *parent = nullptr) : MagicBox(uiDescriptor,parent)
{
    connect(&mRefreshTimer,&QTimer::timeout,this,&TaskWpGlideBox::refreshTimerTick);
    mRefreshTimer.start(500);
    refreshTimerTick();
}

void TaskWpGlideBox::refreshTimerTick()
{
    float glide = TaskManager::instance().task.getGlideWp();
    if(glide < 100 && glide > 0)
        setValue(QString::number(glide,'f',1));
    else setValue("--");
}
