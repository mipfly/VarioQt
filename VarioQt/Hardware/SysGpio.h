#ifndef SYSGPIO_H
#define SYSGPIO_H

#include <QObject>
#include <QString>
#include <QTimer>

class SysGpio : public QObject
{
    Q_OBJECT
public:
    enum PinDirection{Input,Output};
    explicit SysGpio(int gpioPin, int buttonNumber, QObject *parent = nullptr);
    void writePin(int value);
    int readPin();
    void setDirection(PinDirection dir);
    void setLongPressTimeout(int longPressTimeout, int poolInterval = 25);

private:
    static const QString mSysFsBase;

    QTimer mPoolTimer;
    QString mValuePath;
    int mButtonNumber;
    int mGpioPin;
    int mLongPressTimeout;
    int mPressTime = 0;
    int mPoolInterval;

    void exportPin();

signals:
    void gpioPressed(int buttonNumber);
    void gpioLongPressed(int buttonNumber);

public slots:

private slots:
    void poolTimerTick();
};

#endif // SYSGPIO_H
