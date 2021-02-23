#ifndef AVGCLIMBBOX_H
#define AVGCLIMBBOX_H

#include <QTimer>
#include "BasicVerticalSpeedBox.h"


class AvgClimbBox : public BasicVerticalSpeedBox
{
public:
    AvgClimbBox(UiElementDescriptor uiDescriptor,QWidget *parent = nullptr);

private:
    QTimer mRefreshTimer;

private slots:
    void refreshTimerTick();
};

#endif // AVGCLIMBBOX_H
