#include "BasicHeightBox.h"

BasicHeightBox::BasicHeightBox(UiElementDescriptor uiDescriptor, QWidget *parent) : MagicBox(uiDescriptor,parent)
{
    enableNumericTypography();

}
void BasicHeightBox::setHeight(Height height)
{
    if(mUiElementDescriptor.unit == "ft")
    {
        setNumericState(height.toFeets());
        setValue(QString::number(height.toFeets(),'f',0));
    }
    else
    {
        setNumericState(height.toMeters());
        setValue(QString::number(height.toMeters(),'f',0));
        setUnit("m");
    }
}
