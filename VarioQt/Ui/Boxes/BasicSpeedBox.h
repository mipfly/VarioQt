#ifndef BASICSPEEDBOX_H
#define BASICSPEEDBOX_H

#include "../MagicBox.h"

#include "Ui/Utils/UiElementDescriptor.h"
#include "UnitsUtils/Speed.h"

class BasicSpeedBox : public MagicBox
{
public:
    BasicSpeedBox(UiElementDescriptor uiDescriptor,QWidget *parent = nullptr);
protected:
    void setSpeed(Speed speed);
};

#endif // BASICSPEEDBOX_H
