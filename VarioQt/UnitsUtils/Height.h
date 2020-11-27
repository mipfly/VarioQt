#ifndef HEIGHT_H
#define HEIGHT_H

#include "Distance.h"

class Height : public Distance
{
public:
    Height();
    Height(const Distance &distance):Distance(distance){}
};

#endif // HEIGHT_H
