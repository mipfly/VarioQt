#ifndef BOOTLOADER_H
#define BOOTLOADER_H
#include <QString>
#include <QFile>
#include <QObject>
#include <QtSerialPort/QSerialPort>
#include "Hardware/SysGpio.h"

class Bootloader : public QObject
{
    Q_OBJECT
public:
    Bootloader(int gpioNumber, QString bootloadFile, QString portName);
    ~Bootloader();
    bool init();
    bool flash();
    void close();
private:
    SysGpio mResetPin;
    QFile mFirmwareFile;
    QSerialPort mSerialPort;
    bool mUseGpio;

    // Wait for a specific byte, discarding noise. Returns false on timeout or 'e'.
    bool waitForByte(char expected, int timeoutMs);
    char blockReceive(int timeoutMs);

    // Chunk size: 64 bytes matches the original USB CDC protocol.
    // At 115200 baud each chunk takes ~5.5ms; 10ms inter-chunk delay
    // gives the ESP32 time to XOR-decrypt and call esp_ota_write.
    static constexpr int CHUNK_SIZE           = 64;
    static constexpr int INTER_CHUNK_DELAY_MS = 10;
    static constexpr int HANDSHAKE_TIMEOUT_MS = 30000; // covers partition erase (~4-5s)

signals:
    void progress(int prec);
    void erasing();
    void done();
};
#endif // BOOTLOADER_H
