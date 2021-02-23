#ifndef TASKFLOWNDISTANCEBOX_H
#define TASKFLOWNDISTANCEBOX_H

#include <QTimer>
#include "BasicDistanceBox.h"

class TaskFlownDistanceBox : public BasicDistanceBox
{
public:
    TaskFlownDistanceBox(UiElementDescriptor uiDescriptor, QWidget *parent);

private:
    QTimer mRefreshTimer;

private slots:
    void refreshTimerTick();
};

#endif // THERMALDISTANCEBOX_H
