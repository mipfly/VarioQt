#ifndef HEADWINDBOX_H
#define HEADWINDBOX_H
#include "BasicSpeedBox.h"

#include <QTimer>

#include "Ui/Utils/UiElementDescriptor.h"

class HeadWindBox : public BasicSpeedBox
{
public:
    explicit HeadWindBox(UiElementDescriptor uiDescriptor, QWidget *parent);

private:
    QTimer mRefreshTimer;

private slots:
    void refreshTimerTick();

signals:

public slots:
};
#endif // TRUEAIRSPEEDBOX_H
