#ifndef BASEUNIT_H
#define BASEUNIT_H


class BaseUnit
{
public:
    BaseUnit(float value = 0);

    float value() const;
    void setValue(float value);

    friend BaseUnit operator+(const BaseUnit &u1, const BaseUnit &u2);
    friend BaseUnit operator-(const BaseUnit &u1, const BaseUnit &u2);
    friend bool operator>(const BaseUnit &u1, const BaseUnit &u2);
    friend bool operator>=(const BaseUnit &u1, const BaseUnit &u2);
    friend bool operator<(const BaseUnit &u1, const BaseUnit &u2);
    friend bool operator<=(const BaseUnit &u1, const BaseUnit &u2);

protected:
    float mValue;
};

#endif // BASEUNIT_H
