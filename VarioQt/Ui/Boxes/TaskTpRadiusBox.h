#ifndef TASKTPRADIUSBOX_H
#define TASKTPRADIUSBOX_H

#include <QTimer>
#include "BasicDistanceBox.h"

class TaskTpRadiusBox : public BasicDistanceBox
{
public:
    TaskTpRadiusBox(UiElementDescriptor uiDescriptor, QWidget *parent);

private:
    QTimer mRefreshTimer;

private slots:
    void refreshTimerTick();
};

#endif // THERMALDISTANCEBOX_H
