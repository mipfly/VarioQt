#ifndef TASKGOALDISTANCEBOX_H
#define TASKGOALDISTANCEBOX_H

#include <QTimer>
#include "BasicDistanceBox.h"

class TaskGoalDistanceBox : public BasicDistanceBox
{
public:
    TaskGoalDistanceBox(UiElementDescriptor uiDescriptor, QWidget *parent);

private:
    QTimer mRefreshTimer;

private slots:
    void refreshTimerTick();
};

#endif // THERMALDISTANCEBOX_H
