#ifndef MIPFLYONE_H
#define MIPFLYONE_H

#ifdef OLDONE
namespace MipFlyOne {
const int GPIO1 = 136;
const int GPIO2 = 137;
const int GPIO3 = 135;
const int GPIO_POWER = 139;
}
#else
namespace MipFlyOne {
const int GPIO1       = 204; // PG12
const int GPIO2       = 205; // PG13
const int GPIO3       = 207; // PG15
const int GPIO_POWER  = 206; // PG14
}
#endif

#endif // MIPFLYONE_H
