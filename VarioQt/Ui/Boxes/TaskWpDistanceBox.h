#ifndef TASKWPDISTANCEBOX_H
#define TASKWPDISTANCEBOX_H

#include <QTimer>
#include "BasicDistanceBox.h"

class TaskWpDistanceBox : public BasicDistanceBox
{
public:
    TaskWpDistanceBox(UiElementDescriptor uiDescriptor, QWidget *parent);

private:
    QTimer mRefreshTimer;

private slots:
    void refreshTimerTick();
};

#endif // THERMALDISTANCEBOX_H
