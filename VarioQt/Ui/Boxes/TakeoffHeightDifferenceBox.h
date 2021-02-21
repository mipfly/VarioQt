#ifndef TAKEOFFHEIGHTDIFFERENCEBOX_H
#define TAKEOFFHEIGHTDIFFERENCEBOX_H

#include <QTimer>

#include "BasicHeightBox.h"

class TakeoffHeightDifferenceBox : public BasicHeightBox
{
public:
    TakeoffHeightDifferenceBox(UiElementDescriptor uiDescriptor, QWidget *parent = nullptr);

private:
    QTimer mRefreshTimer;

private slots:
    void refreshTimerTick();
};

#endif // TAKEOFFHEIGHTDIFFERENCEBOX_H
