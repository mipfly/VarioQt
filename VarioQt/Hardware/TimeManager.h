#ifndef TIMEMANAGER_H
#define TIMEMANAGER_H

#include <QObject>
#include <QDate>
#include <QTime>
#include <QString>

class TimeManager : public QObject
{
    Q_OBJECT
private:
    explicit TimeManager(QObject *parent = nullptr);
    virtual ~TimeManager() {}
    bool mTimeSet = false;
    bool mDateSet = false;
    bool mTimeValid = false;
    int mCheckTimePostscale = 0;

    void setDate(QDate date);
    void setTime(QTime time);

public:
    static TimeManager & instance()
    {
        static TimeManager instance;
        return instance;
    }

    bool timeSet() const;
    bool dateSet() const;
    bool dateTimeSet() const;

public slots:
    void setFixDateStr(QString fixDateStr);
    void setFixTimeStr(QString fixTimeStr);
};

#endif // TIMEMANAGER_H
