#include "BasicSpeedBox.h"

BasicSpeedBox::BasicSpeedBox(UiElementDescriptor uiDescriptor, QWidget *parent) : MagicBox(uiDescriptor,parent)
{
    enableNumericTypography();

}

void BasicSpeedBox::setSpeed(Speed speed)
{
    if(mUiElementDescriptor.unit == "knots")
    {
        setNumericState(speed.toKnots());
        setValue(QString::number(speed.toKnots(),'f',0));
    }
    else if(mUiElementDescriptor.unit == "mi/h")
    {
        setNumericState(speed.toMilesPerHour());
        setValue(QString::number(speed.toMilesPerHour(),'f',0));
    }
    else
    {
        setNumericState(speed.toKilometersPerHour());
        setValue(QString::number(speed.toKilometersPerHour(),'f',0));
    }
}
