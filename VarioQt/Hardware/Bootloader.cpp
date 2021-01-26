#include "Bootloader.h"

#include <QThread>
#include <QDebug>

Bootloader::Bootloader(int gpioNumber, QString bootloadFile, QString portName) : QObject(nullptr),
    mResetPin(gpioNumber,-1)
{
    mResetPin.writePin(1);
    mResetPin.setDirection(SysGpio::PinDirection::Output);

    mFirmwareFile.setFileName(bootloadFile);
    mSerialPort.setPortName(portName);
}

Bootloader::~Bootloader()
{
    qDebug()<<"Bootloader destructed.";
}

bool Bootloader::init()
{
    QThread::usleep(200000);
    //try to open the input file
    if(!mFirmwareFile.open(QIODevice::ReadOnly))
    {
        qDebug()<<"Can't open firmware file!";
        return false;
    }

    //try to open the serialport
    mSerialPort.setBaudRate(QSerialPort::Baud115200);
    mSerialPort.setDataBits(QSerialPort::Data8);
    mSerialPort.setParity(QSerialPort::NoParity);
    mSerialPort.setStopBits(QSerialPort::OneStop);
    mSerialPort.setFlowControl(QSerialPort::NoFlowControl);
    if(!mSerialPort.open(QIODevice::ReadWrite))
    {
        qDebug()<<"Can't open serial port!";
        return false;
    }
    return true;
}

bool Bootloader::flash()
{
    qDebug()<<"Reset mcu";
    mResetPin.writePin(0);
    QThread::usleep(200000);
    mSerialPort.clear();
    mResetPin.writePin(1);
    qDebug()<<"Start mcu";
    char ch;
    emit erasing();
    qDebug()<<"Wait for g";
    ch=blockReceive(2000);
    if(ch!='g')
    {
        qDebug()<<"g not received";
        return false;
    }
    qDebug()<<"Got g";
    mSerialPort.write("t",1);
    mSerialPort.flush();
    QThread::usleep(200000);
    mSerialPort.clear();

    qint64 pos = 0;
    qint64 fileSize = mFirmwareFile.size();
    char buffer[4];
    ch=blockReceive(20000);
    do
    {

        qDebug()<<"Write data:"<<pos;
        pos+=4;
        emit progress((pos*100)/fileSize);
        mFirmwareFile.read(buffer,4);
        mSerialPort.write(buffer,4);
        mSerialPort.flush();
        QThread::usleep(1000);
    }while(!mFirmwareFile.atEnd());

    qDebug()<<"ch="<<ch;

    qDebug()<<"Done";
    return true;
}

void Bootloader::close()
{
    qDebug()<<"Closing serial and firmaware file.";
    mSerialPort.close();
    mFirmwareFile.close();
}

char Bootloader::blockReceive(int timeoutMs)
{
    int bailout=0;
    char ch=0;
    while(mSerialPort.bytesAvailable()==0 && bailout < timeoutMs)
    {
        QThread::usleep(1000);
        bailout ++;
    }
    if(bailout == timeoutMs)return 0;

    mSerialPort.read(&ch,1);
    mSerialPort.clear();
    return ch;
}

