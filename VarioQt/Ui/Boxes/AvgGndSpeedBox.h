#ifndef AVGGNDSPEEDBOX_H
#define AVGGNDSPEEDBOX_H

#include "BasicSpeedBox.h"
#include <QTimer>

class AvgGndSpeedBox : public BasicSpeedBox
{
public:
    explicit AvgGndSpeedBox(UiElementDescriptor descriptor, QWidget *parent = nullptr);

private:
    void refreshTimerTick();
    qint64 mWindowMs = 30000;
    QTimer mRefreshTimer;
};

#endif // AVGGNDSPEEDBOX_H
