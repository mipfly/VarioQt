#include "BasicHeightBox.h"

BasicHeightBox::BasicHeightBox(UiElementDescriptor uiDescriptor, QWidget *parent) : MagicBox(uiDescriptor,parent)
{

}
void BasicHeightBox::setHeight(Height height)
{
    if(mUiElementDescriptor.baseUnit == "ft")
    {
        setValue(QString::number(height.toFeets(),'f',0));
    }
    else
    {
        setValue(QString::number(height.toMeters(),'f',0));
        setUnit("m");
    }
}
