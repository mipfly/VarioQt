#include "FanetPlusInterface.h"
#include <QDebug>
#include <QThread>
#include "Application/VarioQSettings.h"
#include "Avionics/AircraftManager.h"
#include "DataSources/FanetPlusBinaryParser.h"
#include "DataSources/FanetPlusManager.h"

bool FanetPlusInterface::flarmDetected() const
{
    return mFlarmDetected;
}

bool FanetPlusInterface::enabled() const
{
    return mEnabled;
}

void FanetPlusInterface::setEnabled(bool enabled)
{
    mEnabled = enabled;
    VarioQSettings().setValue("FanetPlusInterface/Enabled",mEnabled);
}

FanetPlusInterface::FanetPlusInterface(QObject *parent) : QObject(parent),
    mPowerEn(SysGpio::PH,22,0,this),
    mReset(SysGpio::PI,1,0,this),
    mBootload(SysGpio::PI,0,0,this)
{
#ifdef __ARMEL__
    mSerial.setPortName("/dev/ttyS6");
#else
    mSerial.setPortName("/dev/ttyUSB0");
#endif
    mSerial.setBaudRate(QSerialPort::Baud115200);
    mSerial.setDataBits(QSerialPort::Data8);
    mSerial.setParity(QSerialPort::NoParity);
    mSerial.setStopBits(QSerialPort::OneStop);
    mSerial.setFlowControl(QSerialPort::NoFlowControl);
    mSerial.open(QIODevice::ReadWrite);
    connect(&mSerial,SIGNAL(readyRead()),this,SLOT(dataReady()));

    mReset.setDirection(SysGpio::Output);
    mReset.writePin(0);

    mBootload.setDirection(SysGpio::Output);
    mBootload.writePin(0);

    mPowerEn.setDirection(SysGpio::Output);
    mPowerEn.writePin(0);

    mEnabled = VarioQSettings().value("FanetPlusInterface/Enabled",true).toBool();

    enableModuleIfRequired();

#ifndef __ARMEL__
    QTimer::singleShot(5000,[&]{
        querrySerialNumber();
        querryExpirationDate();
        enableDonglePower();
        enableFlarm();
    });
#endif

    connect(&mRetransmitTimer,SIGNAL(timeout()),this,SLOT(transmitStateData()));
    mRetransmitTimer.start(1000);
}

void FanetPlusInterface::querrySerialNumber()
{
    if(mSerial.isOpen())
    {
        mSerial.write("#FNA\n");
    }
}

void FanetPlusInterface::querryExpirationDate()
{
    if(mSerial.isOpen())
    {
        mSerial.write("#FAX\n");
    }
}

void FanetPlusInterface::enableFlarm()
{
    if(mSerial.isOpen())
    {
        mSerial.write("#FAP 1\n");
    }
}

void FanetPlusInterface::disableFlarm()
{
    if(mSerial.isOpen())
    {
        mSerial.write("#FAP 0\n");
    }
}

void FanetPlusInterface::enableDonglePower()
{
    if(mSerial.isOpen())
    {
        mSerial.write("#DGP powermode 1\n");
    }
}

void FanetPlusInterface::processFanetMessage(QString msg)
{
    if(!msg.startsWith("#"))
    {
        msg = msg.right(msg.count() - msg.indexOf("#"));
        qDebug()<<msg;
        if(!msg.startsWith("#"))return;
    }
    else
    {
        qDebug()<<msg;
    }
    QStringList tokens = msg.split(QRegExp("[, ]"));
    mFlarmDetected = true;
    if(tokens.count()>=2 && tokens.at(0)=="#FNR" && tokens.at(1).trimmed()=="OK")
    {
        mWaitForFNFOk = false;
    }
    if(tokens.count()>2 && tokens.at(0)=="#FNR" && tokens.at(1)=="MSG")
    {
        int msgCode = 0;
        msgCode = tokens.at(2).toInt();
        if(msgCode == 1)
        {
            qDebug()<<"Querry serial number";
            querrySerialNumber();
            querryExpirationDate();
            enableDonglePower();
            enableFlarm();
            mFlarmDetected = true;
        }
    }
    if(tokens.count()>7 && tokens.at(0)=="#FNF")
    {
        FanetPlusBinaryParser binParser(tokens.at(7));
        if(tokens.at(5).toInt(nullptr,16) == FanetPlusBinaryParser::Tracking)
        {
            FanetPlusCraft craft;
            binParser.parseTrackingMessage(&craft);
            craft.setFlarmId(tokens.at(1)+tokens.at(2));
            FanetPlusManager::instance().processCraft(craft);
        }
    }
}

void FanetPlusInterface::enableModuleIfRequired()
{
    if(mEnabled)
    {
        mPowerEn.writePin(1);
        QThread::msleep(100);
        mReset.writePin(1);
    }
    else
    {
        mPowerEn.writePin(0);
    }
}

void FanetPlusInterface::dataReady()
{
    while(mSerial.canReadLine())
    {
        QString msg;
        msg = mSerial.readLine();
        //qDebug()<<"FANET+:"<<msg;
        processFanetMessage(msg);
    }
}

void FanetPlusInterface::transmitStateData()
{
    if(mWaitForFNFOk)
    {
        mFlarmDetected = false;
    }
    Aircraft *myCraft = &AircraftManager::instance().aircraft;
    if(mFlarmDetected)
    {
        QString msg = "#FNS ";
        msg+=""+QString::number(myCraft->coord().getLat().toDouble())+",";
        msg+=""+QString::number(myCraft->coord().getLon().toDouble())+",";
        msg+=""+QString::number(myCraft->mslHeight().toMeters())+",";
        msg+=""+QString::number(myCraft->speed().toKilometersPerHour())+",";
        msg+=""+QString::number(myCraft->verticalSpeed().value())+",";
        msg+=""+QString::number(myCraft->course().toDegrees())+"\n";

        //qDebug()<<">>FANET+:"<<msg;
        mSerial.write(msg.toStdString().c_str(),msg.toStdString().length());
        mWaitForFNFOk = true;
    }
    else{
        mRedetectTimeout++;
        if(mRedetectTimeout==30)
        {
            qDebug()<<"try detecting FANET";
            querrySerialNumber();
            querryExpirationDate();
            enableDonglePower();
            enableFlarm();
            mRedetectTimeout = 0;
        }
    }
}
