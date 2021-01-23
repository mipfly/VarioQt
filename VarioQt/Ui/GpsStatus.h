#ifndef GPSSTATUS_H
#define GPSSTATUS_H

#include <QTimer>

#include "BasicUiElement.h"
#include "Utils/UiElementDescriptor.h"

class GpsStatus : public BasicUiElement
{
    Q_OBJECT
public:
    GpsStatus(UiElementDescriptor uiDescriptor,QWidget *parent);

protected:
    virtual void paintEvent(QPaintEvent *event) Q_DECL_OVERRIDE;

private:
    int showAnimation = 0;
    int _GPSConn = 0;
    QTimer tick;

private slots:
    void timerTick();
};

#endif // GPSSTATUS_H
