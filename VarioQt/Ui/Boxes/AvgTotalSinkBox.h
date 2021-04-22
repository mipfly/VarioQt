#ifndef AVGTOTALSINKBOX_H
#define AVGTOTALSINKBOX_H

#include <QTimer>
#include "BasicVerticalSpeedBox.h"


class AvgTotalSinkBox : public BasicVerticalSpeedBox
{
public:
    AvgTotalSinkBox(UiElementDescriptor uiDescriptor,QWidget *parent = nullptr);

private:
    QTimer mRefreshTimer;

private slots:
    void refreshTimerTick();
};

#endif // AVGCLIMBBOX_H
