#ifndef OLCDISTANCE3TPBOX_H
#define OLCDISTANCE3TPBOX_H

#include <QTimer>
#include "BasicDistanceBox.h"

class OlcDistance3TpBox : public BasicDistanceBox
{
public:
    OlcDistance3TpBox(UiElementDescriptor uiDescriptor, QWidget *parent);

private:
    QTimer mRefreshTimer;

private slots:
    void refreshTimerTick();
};

#endif // THERMALDISTANCEBOX_H
