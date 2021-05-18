#ifndef TRUEAIRSPEEDBOX_H
#define TRUEAIRSPEEDBOX_H

#include "BasicSpeedBox.h"

#include <QTimer>

#include "Ui/Utils/UiElementDescriptor.h"

class TrueAirSpeedBox : public BasicSpeedBox
{
public:
    explicit TrueAirSpeedBox(UiElementDescriptor uiDescriptor, QWidget *parent);

private:
    QTimer mRefreshTimer;

private slots:
    void refreshTimerTick();

signals:

public slots:
};
#endif // TRUEAIRSPEEDBOX_H
