#ifndef SYSGPIO_H
#define SYSGPIO_H
#include <QObject>
#include <QString>
#include <QTimer>
#ifdef __ARMEL__
#include <gpiod.h>
#endif

class SysGpio : public QObject
{
    Q_OBJECT
public:
    enum PinDirection{Input, Output};
    enum PinPort{PA, PB, PC, PD, PE, PF, PG, PH, PI, PJ, PK, PL, PM};

    explicit SysGpio(int gpioPin, int buttonNumber, QObject *parent = nullptr);
    explicit SysGpio(PinPort gpioPinPort, int pinNumber, int buttonNumber, QObject *parent = nullptr);
    explicit SysGpio(const QString &chipName, int gpioPin, int buttonNumber, QObject *parent = nullptr);
    ~SysGpio();

    void writePin(int value);
    int readPin();
    void setDirection(PinDirection dir);
    void deassert();
    void setLongPressTimeout(int longPressTimeout, int poolInterval = 25);
#if (defined(VARIOQT_DESKTOP) || defined(VARIOQT_DESKTOP_SIMULATOR)) && !defined(__ARMEL__)
    // Simulator pin level only; the production polling state machine is reused.
    void setSimulatorPressed(bool pressed) { mSimulatorPressed = pressed; }
    void cancelSimulatorHold() { mSimulatorPressed = false; mPressTime = 0; }
#endif

private:
#if (defined(VARIOQT_DESKTOP) || defined(VARIOQT_DESKTOP_SIMULATOR)) && !defined(__ARMEL__)
    bool mSimulatorPressed = false;
#endif
#ifdef __ARMEL__
    struct gpiod_chip *mChip = nullptr;
    struct gpiod_line *mLine = nullptr;
#endif
    QString mChipName;
    QTimer mPoolTimer;
    int mButtonNumber;
    int mGpioPin;
    int mLongPressTimeout = 1000;
    int mPressTime = 0;
    int mPoolInterval;
    int mEmitPostscale = 0;
    int mEmitPostscaleLimit = 20;
    int mEmitPressedCount = 0;

    bool initGpio();
    void cleanup();

signals:
    void gpioPressed(int buttonNumber);
    void gpioLongPressed(int buttonNumber);
    void gpioRepeatPressed(int button);
    void gpioDown(int buttonNumber);
    void gpioReleased(int buttonNumber);

private slots:
    void poolTimerTick();
};

#endif // SYSGPIO_H
