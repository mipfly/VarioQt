#include "HardwareManager.h"

HardwareManager::HardwareManager(QObject *parent) : QObject(parent),
    btn1(MipFlyOne::GPIO1,1),
    btn2(MipFlyOne::GPIO2,2),
    btn3(MipFlyOne::GPIO3,3),
    btnPower(MipFlyOne::GPIO_POWER,4)
{
    //connect GpioEmulator signals to HM signals
    connect(&gpioEmulator,
            &GpioEmulator::gpioPressed,
            this,
            &HardwareManager::gpioPressed);
    connect(&gpioEmulator,
            &GpioEmulator::gpioLongPressed,
            this,
            &HardwareManager::gpioLongPressed);

    //connect SysGpio signals to HM signals
    connect(&btn1,
            &SysGpio::gpioPressed,
            this,
            &HardwareManager::gpioPressed);
    connect(&btn1,
            &SysGpio::gpioLongPressed,
            this,
            &HardwareManager::gpioLongPressed);

    connect(&btn2,
            &SysGpio::gpioPressed,
            this,
            &HardwareManager::gpioPressed);
    connect(&btn2,
            &SysGpio::gpioLongPressed,
            this,
            &HardwareManager::gpioLongPressed);

    connect(&btn3,
            &SysGpio::gpioPressed,
            this,
            &HardwareManager::gpioPressed);
    connect(&btn3,
            &SysGpio::gpioLongPressed,
            this,
            &HardwareManager::gpioLongPressed);

    connect(&btnPower,
            &SysGpio::gpioPressed,
            this,
            &HardwareManager::gpioPressed);
    connect(&btnPower,
            &SysGpio::gpioLongPressed,
            this,
            &HardwareManager::gpioLongPressed);
}
