#ifndef CURRENTTIMEBOX_H
#define CURRENTTIMEBOX_H

#include <QTimer>

#include "BasicTimeBox.h"

class CurrentTimeBox : public BasicTimeBox
{
    QTimer mRefreshTimer;
public:
    CurrentTimeBox(UiElementDescriptor uiDescriptor,QWidget *parent = nullptr);
private slots:
    void refreshTimerTick();
};

#endif // CURRENTTIMEBOX_H
