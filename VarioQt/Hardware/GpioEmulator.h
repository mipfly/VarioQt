#ifndef GPIOEMULATOR_H
#define GPIOEMULATOR_H

#include <QObject>

class GpioEmulator : public QObject
{
    Q_OBJECT
public:
    explicit GpioEmulator(QObject *parent = nullptr);
    void keyPressed(int key);

signals:
    void gpioPressed(int buttonNumber);
    void gpioLongPressed(int buttonNumber);

public slots:
};

#endif // GPIOEMULATOR_H
