#include "BasicSpeedBox.h"

BasicSpeedBox::BasicSpeedBox(UiElementDescriptor uiDescriptor, QWidget *parent) : MagicBox(uiDescriptor,parent)
{
    enableNumericTypography();

}

void BasicSpeedBox::setSpeed(Speed speed)
{
    if(mUiElementDescriptor.unit == "knots")
    {
        setValue(QString::number(speed.toKnots(),'f',0));
    }
    else if(mUiElementDescriptor.unit == "mi/h")
    {
        setValue(QString::number(speed.toMilesPerHour(),'f',0));
    }
    else
    {
        setValue(QString::number(speed.toKilometersPerHour(),'f',0));
    }
}
