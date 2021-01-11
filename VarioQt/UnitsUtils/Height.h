#ifndef HEIGHT_H
#define HEIGHT_H

#include "Distance.h"

class Height : public Distance
{
public:
    Height();
    Height(const Distance &distance) : Distance(distance){}
    Height(const BaseUnit &bu) : Distance(bu){}
};

#endif // HEIGHT_H
