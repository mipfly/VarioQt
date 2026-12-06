#include "Hardware/ButtonInputTrace.h"
#include "SysGpio.h"
#include <QString>
#include <QTimer>
#include <QDebug>
#ifdef __ARMEL__
#include <gpiod.h>
#endif

SysGpio::SysGpio(int gpioPin, int buttonNumber, QObject *parent)
    : QObject(parent), mChipName("gpiochip0"), mButtonNumber(buttonNumber),
    mGpioPin(gpioPin), mPoolInterval(25)
#ifdef __ARMEL__
    , mChip(nullptr), mLine(nullptr)
#endif
{
    connect(&mPoolTimer, &QTimer::timeout, this, &SysGpio::poolTimerTick);
    initGpio();
}

SysGpio::SysGpio(const QString &chipName, int gpioPin, int buttonNumber, QObject *parent)
    : QObject(parent), mChipName(chipName), mButtonNumber(buttonNumber),
    mGpioPin(gpioPin), mPoolInterval(25)
#ifdef __ARMEL__
    , mChip(nullptr), mLine(nullptr)
#endif
{
    connect(&mPoolTimer, &QTimer::timeout, this, &SysGpio::poolTimerTick);
    initGpio();
}

SysGpio::SysGpio(SysGpio::PinPort gpioPinPort, int pinNumber, int buttonNumber, QObject *parent)
    : SysGpio(gpioPinPort * 32 + pinNumber, buttonNumber, parent)
{
}

SysGpio::~SysGpio()
{
    cleanup();
}

bool SysGpio::initGpio()
{
    ONEX_INPUT_EVENT("device","sysgpio","init",mButtonNumber,mGpioPin);
    qDebug() << "Initializing gpio" << mGpioPin << "as btn" << mButtonNumber;

#ifdef __ARMEL__
    // Open GPIO chip
    mChip = gpiod_chip_open_by_name(mChipName.toUtf8().constData());
    if (!mChip) {
        ONEX_INPUT_EVENT("device","sysgpio","chip-failed",mButtonNumber,errno);
        qWarning() << "Failed to open GPIO chip:" << mChipName;
        return false;
    }

    // Get GPIO line
    mLine = gpiod_chip_get_line(mChip, mGpioPin);
    if (!mLine) {
        ONEX_INPUT_EVENT("device","sysgpio","line-failed",mButtonNumber,errno);
        qWarning() << "Failed to get GPIO line:" << mGpioPin;
        cleanup();
        return false;
    }

    ONEX_INPUT_EVENT("device","sysgpio","line-ready",mButtonNumber,mGpioPin);
    return true;
#else
    qDebug() << "Running on desktop - GPIO simulation mode";
    return true;
#endif
}

/* Hand the pin back as a high-impedance input.

   Releasing a gpiod line does not undo the pad configuration: the kernel drops
   the descriptor but leaves direction and level exactly as they were, so a line
   the application drove stays an output at its last value long after the process
   that requested it is gone, with nothing left running to change it. Whatever
   sits on the other end of that net keeps seeing a driven signal instead of the
   idle state it expects. Requesting the line as an input puts the pad back to
   high-Z; only then is letting go of it actually neutral. */
void SysGpio::deassert()
{
    mPoolTimer.stop();

#ifdef __ARMEL__
    if (!mLine)return;

    if (gpiod_line_is_requested(mLine))
        gpiod_line_release(mLine);

    if (gpiod_line_request_input(mLine, "SysGpio") < 0)
        qWarning() << "Failed to hand GPIO" << mGpioPin << "back as an input";
#else
    qDebug() << "Desktop mode: would deassert GPIO" << mGpioPin;
#endif
}

void SysGpio::cleanup()
{
    mPoolTimer.stop();

#ifdef __ARMEL__
    if (mLine) {
        // Never leave the pad latched at whatever it was last driven to.
        deassert();
        gpiod_line_release(mLine);
        mLine = nullptr;
    }

    if (mChip) {
        gpiod_chip_close(mChip);
        mChip = nullptr;
    }
#endif
}

void SysGpio::writePin(int value)
{
#ifdef __ARMEL__
    if (!mLine) {
        qWarning() << "GPIO line not initialized";
        return;
    }

    int ret = gpiod_line_set_value(mLine, value);
    if (ret < 0) {
        qWarning() << "Failed to write GPIO pin" << mGpioPin;
    }
#else
    qDebug() << "Desktop mode: Would write" << value << "to GPIO" << mGpioPin;
#endif
}

int SysGpio::readPin()
{
#ifdef __ARMEL__
    if (!mLine) {
        qWarning() << "GPIO line not initialized";
        return 1;
    }

    int ret = gpiod_line_get_value(mLine);
    if (ret < 0) {
        qWarning() << "Failed to read GPIO pin" << mGpioPin;
        return 1;
    }

    return ret;
#else
    // Desktop mode: simulate unpressed button (high)
#if defined(VARIOQT_DESKTOP) || defined(VARIOQT_DESKTOP_SIMULATOR)
    return mSimulatorPressed ? 0 : 1;
#else
    return 1;
#endif
#endif
}

void SysGpio::setDirection(SysGpio::PinDirection dir)
{
#ifdef __ARMEL__
    if (!mLine) {
        qWarning() << "GPIO line not initialized";
        return;
    }

    qDebug() << "Setting direction for GPIO" << mGpioPin;

    // Release line if already requested
    if (gpiod_line_is_requested(mLine)) {
        gpiod_line_release(mLine);
    }

    int ret;
    if (dir == PinDirection::Input) {
        // Request line as input
        ret = gpiod_line_request_input(mLine, "SysGpio");
        if (ret < 0) {
            ONEX_INPUT_EVENT("device","sysgpio","input-failed",mButtonNumber,errno);
            qWarning() << "Failed to request GPIO line as input";
            return;
        }

        ONEX_INPUT_EVENT("device","sysgpio","input-ready",mButtonNumber,mGpioPin);
        mPoolTimer.setInterval(mPoolInterval);
        mPoolTimer.start();
    }
    else {
        // Request line as output with initial value
        int initialValue = readPin();
        ret = gpiod_line_request_output(mLine, "SysGpio", initialValue);
        if (ret < 0) {
            qWarning() << "Failed to request GPIO line as output";
            return;
        }
    }
#else
    qDebug() << "Desktop mode: Setting GPIO" << mGpioPin << "direction to"
             << (dir == PinDirection::Input ? "Input" : "Output");

    if (dir == PinDirection::Input) {
        mPoolTimer.setInterval(mPoolInterval);
        mPoolTimer.start();
    }
#endif
}

void SysGpio::setLongPressTimeout(int longPressTimeout, int poolInterval)
{
    mLongPressTimeout = longPressTimeout;
    mPoolInterval = poolInterval;
    mPoolTimer.setInterval(mPoolInterval);
}

void SysGpio::poolTimerTick()
{
    if (readPin() == 0) {
        if (mPressTime == 0) {
            ONEX_INPUT_EVENT("ingress","sysgpio","Down",mButtonNumber,0);
            emit gpioDown(mButtonNumber);
        }
        if (mPressTime >= 0) {
            mPressTime += mPoolInterval;
        }
        if (mPressTime == -1) {
            mEmitPressedCount += 25;
            if (mEmitPressedCount < 1000) mEmitPostscaleLimit = 20;
            if (mEmitPressedCount > 1000) mEmitPostscaleLimit = 10;
            if (mEmitPressedCount > 2000) mEmitPostscaleLimit = 5;
            if (mEmitPressedCount > 3000) mEmitPostscaleLimit = 3;
            if (mEmitPostscale++ > mEmitPostscaleLimit) {
                mEmitPostscale = 0;
                ONEX_INPUT_EVENT("ingress","sysgpio","Repeat",mButtonNumber,0);
                emit gpioRepeatPressed(mButtonNumber);
            }
        }
    }
    else {
        const bool released = mPressTime != 0;
        if (mPressTime > 0) {
            qDebug() << "BTN pressed:" << mButtonNumber;
            ONEX_INPUT_EVENT("ingress","sysgpio","Short",mButtonNumber,0);
            emit gpioPressed(mButtonNumber);
            mPressTime = 0;
        }
        else {
            mPressTime = 0;
        }
        if (released) { ONEX_INPUT_EVENT("ingress","sysgpio","Released",mButtonNumber,0); emit gpioReleased(mButtonNumber); }
    }

    if (mPressTime > mLongPressTimeout) {
        qDebug() << "BTN long pressed:" << mButtonNumber;
        ONEX_INPUT_EVENT("ingress","sysgpio","Long",mButtonNumber,0);
        emit gpioLongPressed(mButtonNumber);
        mPressTime = -1;
        mEmitPressedCount = 0;
    }
}
