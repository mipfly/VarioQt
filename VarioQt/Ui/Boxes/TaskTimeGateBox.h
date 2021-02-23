#ifndef TASKTIMEGATEBOX_H
#define TASKTIMEGATEBOX_H

#include <QTimer>
#include "BasicTimeBox.h"

class TaskTimeGateBox: public BasicTimeBox
{
    QTimer mRefreshTimer;
public:
    TaskTimeGateBox(UiElementDescriptor uiDescriptor,QWidget *parent = nullptr);
private slots:
    void refreshTimerTick();
};

#endif // ELAPSEDTIMEBOX_H
