#include "BaseUnit.h"

BaseUnit::BaseUnit()
{

}

float BaseUnit::value() const
{
    return mValue;
}

void BaseUnit::setValue(float value)
{
    mValue = value;
}
