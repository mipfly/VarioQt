#ifndef NMEAPARSER_H
#define NMEAPARSER_H

#include <QObject>

class NmeaParser : public QObject
{
    Q_OBJECT
public:
    explicit NmeaParser(QObject *parent = nullptr);

signals:

public slots:
};

#endif // NMEAPARSER_H