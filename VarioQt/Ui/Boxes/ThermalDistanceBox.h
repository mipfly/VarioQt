#ifndef THERMALDISTANCEBOX_H
#define THERMALDISTANCEBOX_H

#include <QTimer>

#include "BasicDistanceBox.h"

class ThermalDistanceBox : public BasicDistanceBox
{
public:
    ThermalDistanceBox(UiElementDescriptor uiDescriptor, QWidget *parent);

private:
    QTimer mRefreshTimer;

private slots:
    void refreshTimerTick();
};

#endif // THERMALDISTANCEBOX_H
