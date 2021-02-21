#ifndef GNDSPEEDBOX_H
#define GNDSPEEDBOX_H

#include "BasicSpeedBox.h"

#include <QTimer>

#include "Ui/Utils/UiElementDescriptor.h"

class GndSpeedBox : public BasicSpeedBox
{
public:
    explicit GndSpeedBox(UiElementDescriptor uiDescriptor, QWidget *parent);

private:
    QTimer mRefreshTimer;

private slots:
    void refreshTimerTick();

signals:

public slots:
};

#endif // GNDSPEEDBOX_H
