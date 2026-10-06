#include "GpioEmulator.h"

GpioEmulator::GpioEmulator(QObject *parent) : QObject(parent)
{

}

void GpioEmulator::keyPressed(int key)
{
    if (key == Qt::Key_Q)
        emit gpioPressed(1);
    if (key == Qt::Key_W)
        emit gpioPressed(2);
    if (key == Qt::Key_E)
        emit gpioPressed(3);
    if (key == Qt::Key_R)
        emit gpioPressed(4);

    if (key == Qt::Key_A)
        emit gpioLongPressed(1);
    if (key == Qt::Key_S)
        emit gpioLongPressed(2);
    if (key == Qt::Key_D)
        emit gpioLongPressed(3);
    if (key == Qt::Key_F)
        emit gpioLongPressed(4);
}

void GpioEmulator::keyRepeated(int buttonNumber)
{
    if(buttonNumber >= 1 && buttonNumber <= 4)
        emit gpioRepeatPressed(buttonNumber);
}
