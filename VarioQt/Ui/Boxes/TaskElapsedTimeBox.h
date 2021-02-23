#ifndef TASKELAPSEDTIMEBOX_H
#define TASKELAPSEDTIMEBOX_H

#include <QTimer>
#include "BasicTimeBox.h"

class TaskElapsedTimeBox: public BasicTimeBox
{
    QTimer mRefreshTimer;
public:
    TaskElapsedTimeBox(UiElementDescriptor uiDescriptor,QWidget *parent = nullptr);
private slots:
    void refreshTimerTick();
};
#endif // TASKELAPSEDTIMEBOX_H
