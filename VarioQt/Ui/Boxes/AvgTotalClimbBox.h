#ifndef AVGTOTALCLIMBBOX_H
#define AVGTOTALCLIMBBOX_H

#include <QTimer>
#include "BasicVerticalSpeedBox.h"


class AvgTotalClimbBox : public BasicVerticalSpeedBox
{
public:
    AvgTotalClimbBox(UiElementDescriptor uiDescriptor,QWidget *parent = nullptr);

private:
    QTimer mRefreshTimer;

private slots:
    void refreshTimerTick();
};

#endif // AVGCLIMBBOX_H
