#ifndef GPIOEMULATOR_H
#define GPIOEMULATOR_H

#include <QObject>

class GpioEmulator : public QObject
{
    Q_OBJECT
public:
    explicit GpioEmulator(QObject *parent = nullptr);
    void keyPressed(int key);

    // Auto-repeat has no key of its own: the real buttons produce it from a
    // held pin, so it is raised directly by button number.
    void keyRepeated(int buttonNumber);

signals:
    void gpioPressed(int buttonNumber);
    void gpioLongPressed(int buttonNumber);
    void gpioRepeatPressed(int buttonNumber);

public slots:
};

#endif // GPIOEMULATOR_H
