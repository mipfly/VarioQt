#ifndef BASICVERTICALSPEEDBOX_H
#define BASICVERTICALSPEEDBOX_H

#include "../MagicBox.h"

#include "Ui/Utils/UiElementDescriptor.h"
#include "UnitsUtils/Speed.h"

class BasicVerticalSpeedBox : public MagicBox
{
public:
    BasicVerticalSpeedBox(UiElementDescriptor uiDescriptor,QWidget *parent = nullptr);
protected:
    void setSpeed(Speed speed);
};
#endif // BASICVERTICALSPEEDBOX_H
