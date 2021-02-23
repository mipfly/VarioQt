#ifndef TASKWPCENTERDISTANCEBOX_H
#define TASKWPCENTERDISTANCEBOX_H

#include <QTimer>
#include "BasicDistanceBox.h"

class TaskWpCenterDistanceBox : public BasicDistanceBox
{
public:
    TaskWpCenterDistanceBox(UiElementDescriptor uiDescriptor, QWidget *parent);

private:
    QTimer mRefreshTimer;

private slots:
    void refreshTimerTick();
};

#endif // THERMALDISTANCEBOX_H
