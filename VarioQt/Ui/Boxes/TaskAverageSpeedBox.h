#ifndef TASKAVERAGESPEED_H
#define TASKAVERAGESPEED_H

#include <QTimer>
#include "BasicSpeedBox.h"


class TaskAverageSpeedBox : public BasicSpeedBox
{
public:
    TaskAverageSpeedBox(UiElementDescriptor uiDescriptor,QWidget *parent = nullptr);

private:
    QTimer mRefreshTimer;

private slots:
    void refreshTimerTick();
};

#endif // TASKAVERAGESPEED_H
