#ifndef BASEUNIT_H
#define BASEUNIT_H


class BaseUnit
{
public:
    BaseUnit();

    float value() const;
    void setValue(float value);

protected:
    float mValue;
};

#endif // BASEUNIT_H
