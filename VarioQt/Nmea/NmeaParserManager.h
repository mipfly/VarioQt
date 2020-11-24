#ifndef NMEAPARSERMANAGER_H
#define NMEAPARSERMANAGER_H

#include <QObject>
#include "NmeaParser.h"

class NmeaParserManager : public QObject
{
    Q_OBJECT
    explicit NmeaParserManager(QObject *parent = nullptr);
    virtual ~NmeaParserManager() {}
public:
    static NmeaParserManager & instance()
    {
        static NmeaParserManager instance;
        return instance;
    }
    NmeaParser parser;


signals:

public slots:
};

#endif // NMEAPARSERMANAGER_H
