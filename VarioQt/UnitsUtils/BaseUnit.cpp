#include "BaseUnit.h"

BaseUnit::BaseUnit(float value)
{
    mValue = value;
}

float BaseUnit::value() const
{
    return mValue;
}

void BaseUnit::setValue(float value)
{
    mValue = value;
}
bool operator>(const BaseUnit &u1, const BaseUnit &u2)
{
    return u1.mValue>u2.mValue;
}
bool operator>=(const BaseUnit &u1, const BaseUnit &u2)
{
    return u1.mValue>=u2.mValue;
}
bool operator<(const BaseUnit &u1, const BaseUnit &u2)
{
    return u1.mValue<u2.mValue;
}
bool operator<=(const BaseUnit &u1, const BaseUnit &u2)
{
    return u1.mValue<=u2.mValue;
}
BaseUnit operator+(const BaseUnit &u1, const BaseUnit &u2)
{
    return BaseUnit(u1.mValue+u2.mValue);
}
BaseUnit operator-(const BaseUnit &u1, const BaseUnit &u2)
{
    return BaseUnit(u1.mValue-u2.mValue);
}
