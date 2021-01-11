#ifndef TAKEOFFDISTANCEBOX_H
#define TAKEOFFDISTANCEBOX_H

#include <QTimer>
#include "BasicDistanceBox.h"

class TakeoffDistanceBox : public BasicDistanceBox
{
public:
    TakeoffDistanceBox(UiElementDescriptor uiDescriptor, QWidget *parent);

private:
    QTimer mRefreshTimer;

private slots:
    void refreshTimerTick();
};

#endif // THERMALDISTANCEBOX_H
