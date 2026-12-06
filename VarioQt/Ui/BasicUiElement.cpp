#include "BasicUiElement.h"

#include <QFont>

BasicUiElement::BasicUiElement(QWidget *parent) : QWidget(parent)
{
    // ST7306 RBW has no subpixel RGB geometry; LCD subpixel AA fringes pack as RbwRed.
    QFont f = font();
    f.setStyleStrategy(QFont::StyleStrategy(f.styleStrategy() | QFont::NoSubpixelAntialias));
    setFont(f);
    show();
}

void BasicUiElement::setFunctionFocusable(bool focusable)
{
    mFunctionFocusable = focusable;
}

bool BasicUiElement::setFocus()
{
    if(mFunctionFocusable)
    {
        if(!mFunctionFocused)
        {
            mFunctionFocused = true;
            return true;
        }
    }
    return false;
}

bool BasicUiElement::looseFocus()
{
    if(mFunctionFocusable)
    {
        if(mFunctionFocused)
        {
            mFunctionFocused = false;
            return true;
        }
    }
    return false;
}

bool BasicUiElement::hasFocus()
{
    return mFunctionFocused;
}
