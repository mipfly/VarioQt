#include "SysGpio.h"

#include <QString>
#include <QTimer>
#include <QFile>
#include <QDebug>

const QString SysGpio::mSysFsBase = "/sys/class/gpio";

SysGpio::SysGpio(int gpioPin, int buttonNumber, QObject *parent) : QObject(parent)
{
    mGpioPin = gpioPin;
    mButtonNumber = buttonNumber;
    mPoolInterval = 25;
    mValuePath = mSysFsBase+"/gpio"+QString::number(gpioPin)+"/value";
    connect(&mPoolTimer,&QTimer::timeout,
            this,&SysGpio::poolTimerTick);
    exportPin();
}

SysGpio::SysGpio(SysGpio::PinPort gpioPinPort, int pinNumber, int buttonNumber, QObject *parent):SysGpio(gpioPinPort*32+pinNumber,buttonNumber,parent)
{

}

void SysGpio::writePin(int value)
{
    QFile f(mValuePath);
    f.open(QIODevice::Append);
    char ch;
    ch = (value == 1) ? '1' : '0';
    f.write(&ch,1);
    f.close();
}

int SysGpio::readPin()
{
    int ret = 1;
    QFile f(mValuePath);
    f.open(QIODevice::ReadOnly);
    QByteArray r = f.read(1);
    if(r[0]=='0')ret = 0;
    f.close();
    return ret;
}

void SysGpio::exportPin()
{
    qDebug()<<"Exporting gpio"<<mGpioPin<<" as btn"<<mButtonNumber;
    QFile f(mSysFsBase+"/export");
    f.open(QIODevice::Append);
    f.write(QString::number(mGpioPin).toUtf8());
    f.close();
}

void SysGpio::setDirection(SysGpio::PinDirection dir)
{
    QString directionPath = mSysFsBase+"/gpio"+QString::number(mGpioPin)+"/direction";
    qDebug()<<"directionPath="<<directionPath;
    QFile f(directionPath);
    if(dir == PinDirection::Input)
    {
        f.open(QIODevice::Append);
        f.write("in");
        f.close();
        mPoolTimer.setInterval(mPoolInterval);
        mPoolTimer.start();
    }
    else
    {
        QString val;
        if(readPin()==1)
            val = "high";
        else
            val = "low";
        f.open(QIODevice::Append);
        f.write(val.toUtf8());
        f.close();
    }
}

void SysGpio::setLongPressTimeout(int longPressTimeout, int poolInterval)
{
    mLongPressTimeout = longPressTimeout;
    mPoolInterval = poolInterval;
    mPoolTimer.setInterval(mPoolInterval);
}

void SysGpio::poolTimerTick()
{
    if(readPin() == 0)
    {
        if(mPressTime == 0)emit gpioDown(mButtonNumber);
        if(mPressTime >= 0)mPressTime += mPoolInterval;
        if(mPressTime == -1)
        {
            mEmitPressedCount +=25;
            if(mEmitPressedCount < 1000)mEmitPostscaleLimit = 20;
            if(mEmitPressedCount > 1000)mEmitPostscaleLimit = 10;
            if(mEmitPressedCount > 2000)mEmitPostscaleLimit = 5;
            if(mEmitPressedCount > 3000)mEmitPostscaleLimit = 3;
            if(mEmitPostscale++ > mEmitPostscaleLimit)
            {
                mEmitPostscale = 0;
                emit gpioRepeatPressed(mButtonNumber);
            }
        }
    }
    else
    {
        if(mPressTime>0)
        {
            qDebug()<<"BTN pressed:"<<mButtonNumber;
            emit gpioPressed(mButtonNumber);
            mPressTime = 0;
        }
        else
        {
            mPressTime = 0;
        }
    }
    if(mPressTime>mLongPressTimeout)
    {
        qDebug()<<"BTN long pressed:"<<mButtonNumber;
        emit gpioLongPressed(mButtonNumber);
        mPressTime = -1;
        mEmitPressedCount = 0;
    }
}
