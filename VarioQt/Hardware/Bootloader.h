#ifndef BOOTLOADER_H
#define BOOTLOADER_H

#include <QString>
#include <QFile>
#include <QObject>
#include <QtSerialPort/QSerialPort>

#include "Hardware/SysGpio.h"

class Bootloader : public QObject
{
    Q_OBJECT
public:
    Bootloader(int gpioNumber, QString bootloadFile, QString portName);
    ~Bootloader();

    bool init();
    bool flash();
    void close();

private:
    SysGpio mResetPin;
    QFile mFirmwareFile;
    QSerialPort mSerialPort;

    char blockReceive(int timeoutMs);

signals:
    void progress(int prec);
    void erasing();
    void done();
};

#endif // BOOTLOADER_H
