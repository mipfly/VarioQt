#ifndef TASKSSSSPEEDBOX_H
#define TASKSSSSPEEDBOX_H

#include <QTimer>
#include "BasicSpeedBox.h"


class TaskSSSSpeedBox : public BasicSpeedBox
{
public:
    TaskSSSSpeedBox(UiElementDescriptor uiDescriptor,QWidget *parent = nullptr);

private:
    QTimer mRefreshTimer;

private slots:
    void refreshTimerTick();
};


#endif // TASKSSSSPEEDBOX_H
