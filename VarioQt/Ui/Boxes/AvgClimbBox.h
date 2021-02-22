#ifndef AVGCLIMBBOX_H
#define AVGCLIMBBOX_H

#include <QTimer>
#include "../MagicBox.h"


class AvgClimbBox : public MagicBox
{
public:
    AvgClimbBox(UiElementDescriptor uiDescriptor,QWidget *parent = nullptr);

private:
    QTimer mRefreshTimer;

private slots:
    void refreshTimerTick();
};

#endif // AVGCLIMBBOX_H
