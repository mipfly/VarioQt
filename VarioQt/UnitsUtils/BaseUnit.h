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

struct SensorData {
    struct Gyroscope {
        float x;
        float y;
        float z;
    } gyroscope;

    struct Accelerometer {
        float x;
        float y;
        float z;
    } accelerometer;

    struct Magnetometer {
        float x;
        float y;
        float z;
    } magnetometer;
};

#endif // BASEUNIT_H
