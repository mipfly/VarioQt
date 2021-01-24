#ifndef NMEAPARSERMANAGER_H
#define NMEAPARSERMANAGER_H

#include <QObject>
#include "NmeaParser.h"

class NmeaParserManager : public QObject
{
    Q_OBJECT
    explicit NmeaParserManager(QObject *parent = nullptr);
    virtual ~NmeaParserManager() {}
    bool mGpsSignalGood = false;
    bool mGpsDataGood = false;
    QString mVarioSerialNumber;
public:
    static NmeaParserManager & instance()
    {
        static NmeaParserManager instance;
        return instance;
    }
    NmeaParser parser;

    bool gpsSignalGood() const;

    bool gpsDataGood() const;

    QString varioSerialNumber() const;

signals:

public slots:

private slots:
    void fixSignalGoodReceived(bool fix);
    void fixDataGoodReceived();

    void varioFirmwareReceived(QString version);
    void varioSerialNumberReceived(QString serial);
};

#endif // NMEAPARSERMANAGER_H
