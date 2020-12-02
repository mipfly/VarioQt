#include "BasicUiElement.h"

BasicUiElement::BasicUiElement(QWidget *parent) : QWidget(parent)
{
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
