#include "Bootloader.h"
#include <QThread>
#include <QDebug>

// ---------------------------------------------------------------------------
// Construction / destruction
// ---------------------------------------------------------------------------

Bootloader::Bootloader(int gpioNumber, QString bootloadFile, QString portName)
    : QObject(nullptr),
    mResetPin(gpioNumber, -1),
    mUseGpio(gpioNumber >= 0)
{
    if (mUseGpio)
    {
        mResetPin.writePin(1);
        mResetPin.setDirection(SysGpio::PinDirection::Output);
    }
    mFirmwareFile.setFileName(bootloadFile);
    mSerialPort.setPortName(portName);
}

Bootloader::~Bootloader()
{
    qDebug() << "Bootloader destructed.";
}

// ---------------------------------------------------------------------------
// init
// ---------------------------------------------------------------------------

bool Bootloader::init()
{
#ifdef VARIOQT_DESKTOP
    qWarning() << "Firmware serial access unavailable on desktop";
    return false;
#else
    QThread::usleep(200000);

    if (!mFirmwareFile.open(QIODevice::ReadOnly))
    {
        qDebug() << "Can't open firmware file!";
        return false;
    }

    mSerialPort.setBaudRate(QSerialPort::Baud115200);
    mSerialPort.setDataBits(QSerialPort::Data8);
    mSerialPort.setParity(QSerialPort::NoParity);
    mSerialPort.setStopBits(QSerialPort::OneStop);
    mSerialPort.setFlowControl(QSerialPort::NoFlowControl);

    if (!mSerialPort.open(QIODevice::ReadWrite))
    {
        qDebug() << "Can't open serial port!";
        return false;
    }

    return true;
#endif
}

// ---------------------------------------------------------------------------
// flash
//
// Protocol (mirrors usb.c exactly):
//
//   Qt                       ESP32
//   ──────────────────────────────────────────────────────────────────
//   $LOADFW\r\n   ──────►   esp_ota_begin (erases partition, ~4s)
//                 ◄──────   'x'   (erase complete, ready for trigger)
//   't'           ──────►   enters write mode
//                 ◄──────   'g'   (ready to receive binary stream)
//   [file bytes]  ──────►   XOR decrypt → esp_ota_write → sends 'g' per chunk
//                            (Qt does NOT wait for per-chunk 'g' — streams flat out)
//   [end of file]            inactivity watchdog fires → esp_ota_end → esp_restart
// ---------------------------------------------------------------------------

bool Bootloader::flash()
{
#ifdef VARIOQT_DESKTOP
    qWarning() << "Firmware flashing unavailable on desktop";
    return false;
#else
    // ------------------------------------------------------------------
    // 1.  Optional hardware reset
    // ------------------------------------------------------------------
    if (mUseGpio)
    {
        qDebug() << "Resetting MCU via GPIO";
        mResetPin.writePin(0);
        QThread::usleep(200000);
        mSerialPort.clear();
        mResetPin.writePin(1);
        qDebug() << "MCU released from reset";
        QThread::msleep(1000); // wait for boot
    }

    mSerialPort.clear();

    // ------------------------------------------------------------------
    // 2.  Send $LOADFW and wait for 'x'
    //     The device erases the OTA partition before sending 'x' — this
    //     can take 4–5 seconds, so we use a long timeout.
    // ------------------------------------------------------------------
    emit erasing();
    qDebug() << "Sending $LOADFW";
    mSerialPort.write("$LOADFW\r\n", 9);
    mSerialPort.flush();

    qDebug() << "Waiting for 'x' (partition erase in progress...)";
    if (!waitForByte('x', 30000))
    {
        qDebug() << "Timed out or error waiting for 'x'";
        return false;
    }
    qDebug() << "Got 'x' — erase complete, device ready";

    // ------------------------------------------------------------------
    // 3.  Send 't' trigger and wait for 'g'
    //     This is the one confirmed ACK before streaming begins.
    // ------------------------------------------------------------------
    mSerialPort.clear();
    mSerialPort.write("t", 1);
    mSerialPort.flush();

    qDebug() << "Waiting for 'g'";
    if (!waitForByte('g', 5000))
    {
        qDebug() << "Timed out waiting for 'g'";
        return false;
    }
    qDebug() << "Got 'g' — starting binary stream";

    // ------------------------------------------------------------------
    // 4.  Stream the pre-encrypted firmware file.
    //
    //     The device sends a 'g' after each chunk write, but Qt does NOT
    //     wait for it — identical to the original usb.c/Bootloader design
    //     where data is streamed continuously.
    //
    //     The inter-chunk delay gives the ESP32 time to call esp_ota_write
    //     without its UART RX buffer overflowing.  At 115200 baud a 64-byte
    //     chunk takes ~5.5ms to transmit; 10ms delay is comfortable.
    // ------------------------------------------------------------------
    const qint64 fileSize = mFirmwareFile.size();
    qint64       pos      = 0;
    char         buffer[CHUNK_SIZE];

    while (!mFirmwareFile.atEnd())
    {
        qint64 bytesRead = mFirmwareFile.read(buffer, CHUNK_SIZE);
        if (bytesRead <= 0)
            break;

        mSerialPort.write(buffer, bytesRead);
        mSerialPort.flush();

        pos += bytesRead;
        emit progress((int)((pos * 100) / fileSize));

        QThread::msleep(INTER_CHUNK_DELAY_MS);
    }

    qDebug() << "Transfer complete —" << pos << "of" << fileSize << "bytes sent";

    // Give the device time to process the last chunk, then send the
    // finish marker so it calls esp_ota_end immediately rather than
    // waiting for the full inactivity timeout (~2 seconds).
    QThread::msleep(200);
    mSerialPort.write("f", 1);
    mSerialPort.flush();
    qDebug() << "Finish marker sent — device will reboot shortly";

    emit done();
    return true;
#endif
}

// ---------------------------------------------------------------------------
// close
// ---------------------------------------------------------------------------

void Bootloader::close()
{
    qDebug() << "Closing serial port and firmware file.";
    mSerialPort.close();
    mFirmwareFile.close();
}

// ---------------------------------------------------------------------------
// waitForByte
//
// Blocks until 'expected' or 'e' (device error) is received, or timeout.
// All other bytes are silently discarded (guards against line noise).
// Returns false on timeout or if 'e' is received.
// ---------------------------------------------------------------------------

bool Bootloader::waitForByte(char expected, int timeoutMs)
{
    int waited = 0;
    while (waited < timeoutMs)
    {
        if (mSerialPort.bytesAvailable() > 0)
        {
            char ch = 0;
            mSerialPort.read(&ch, 1);
            if (ch == expected)
                return true;
            if (ch == 'e')
            {
                qDebug() << "Device sent error byte 'e'";
                return false;
            }
            // Discard noise — do not advance the timer
            qDebug() << "waitForByte: discarding 0x" << Qt::hex << (uint8_t)ch;
            continue;
        }
        QThread::msleep(1);
        waited++;
    }
    qDebug() << "waitForByte: timeout after" << timeoutMs << "ms waiting for" << expected;
    return false;
}

// ---------------------------------------------------------------------------
// blockReceive  (kept for any future use)
// ---------------------------------------------------------------------------

char Bootloader::blockReceive(int timeoutMs)
{
    int  waited = 0;
    char ch     = 0;
    while (waited < timeoutMs)
    {
        if (mSerialPort.bytesAvailable() > 0)
        {
            mSerialPort.read(&ch, 1);
            return ch;
        }
        QThread::msleep(1);
        waited++;
    }
    qDebug() << "blockReceive: timeout after" << timeoutMs << "ms";
    return 0;
}
