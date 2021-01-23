#ifndef BNEPSTATUS_H
#define BNEPSTATUS_H

#include <QTimer>

#include "BasicUiElement.h"
#include "Utils/UiElementDescriptor.h"

class BnepStatus : public BasicUiElement
{
    Q_OBJECT
public:
    BnepStatus(UiElementDescriptor uiDescriptor,QWidget *parent);

protected:
    virtual void paintEvent(QPaintEvent *event) Q_DECL_OVERRIDE;

private:
    int showAnimation = 0;
    QTimer tick;

private slots:
    void timerTick();
};
#endif // BNEPSTATUS_H
