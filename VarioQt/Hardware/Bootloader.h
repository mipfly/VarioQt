#ifndef BOOTLOADER_H
#define BOOTLOADER_H
#include <QByteArray>
#include <QString>
#include <functional>
#include <memory>

// MCU "Flash Std." firmware transfer (MCU-2A/2B).
//
// The wire protocol, GPIO reset sequence, block size and pacing are the original
// MipFly ones and are preserved byte for byte:
//
//   reset line high + output; 200 ms; open serial 115200 8N1, no flow control
//   reset low; 200 ms; clear; reset high; 1000 ms           (MCU boot)
//   clear; "$LOADFW\r\n"; wait 'x' (30 s, partition erase)
//   clear; "t";           wait 'g' (5 s)
//   firmware in 64-byte blocks, 10 ms after each block; per-block replies are not awaited
//   200 ms; "f"                                             (finish marker)
//
// A received 'e' while waiting for 'x' or 'g' is a refusal. The MCU sends no final
// acknowledgement: a completed transfer never proves that the firmware was accepted.
//
// Bootloader::run() executes entirely on the calling (worker) thread. The serial link,
// the reset line and every buffer are created, used and destroyed on that thread, and
// are released on every return path. Every wait uses a monotonic deadline that incoming
// bytes cannot extend.

// Serial link to the MCU. Created, used and destroyed on the worker thread only.
class McuSerialLink
{
public:
    virtual ~McuSerialLink() {}
    virtual bool open() = 0;                // 115200 8N1, no flow control, read/write
    virtual bool clear() = 0;               // discard pending input and output
    // Writes and drains up to len bytes within timeoutMs. Returns the bytes written
    // (possibly fewer than len), 0 if nothing could be written in time, -1 on error.
    // A link must never report bytes it may still resend.
    virtual qint64 write(const char *data, qint64 len, int timeoutMs) = 0;
    // Waits up to timeoutMs (0: poll) for input; returns what is available, maybe empty.
    virtual QByteArray read(int timeoutMs) = 0;
    virtual bool failed() const = 0;        // unrecoverable I/O error seen
    virtual QString errorString() const = 0;
    virtual void close() = 0;
};

// MCU reset line. prepare() keeps the original order: drive high, then make it an output.
// Destruction hands the line back (high impedance).
class McuResetLine
{
public:
    virtual ~McuResetLine() {}
    virtual void prepare() = 0;
    virtual void set(int level) = 0;
};

// Monotonic time source; tests inject a virtual clock.
class McuClock
{
public:
    virtual ~McuClock() {}
    virtual qint64 nowMs() = 0;
    virtual void sleepMs(int ms) = 0;
};

class SteadyMcuClock : public McuClock
{
public:
    qint64 nowMs() override;
    void sleepMs(int ms) override;
};

// QSerialPort implementation; must be constructed on the thread that uses it.
std::unique_ptr<McuSerialLink> makeQtMcuSerialLink(const QString &portName);

class Bootloader
{
public:
    enum class Result {
        InitializationFailed,          // worker resources could not be created
        SerialUnavailable,             // port not opened, or I/O error before streaming
        HandshakeFailed,               // no 'x'/'g' in time, or 'e' received
        TransferFailed,                // stream or finish marker incomplete
        TransferCompletedUnconfirmed   // every byte and 'f' written; acceptance unknown
    };

    struct Report {
        Result result = Result::InitializationFailed;
        QString detail;
        qint64 firmwareBytes = 0;
        qint64 bytesStreamed = 0;      // firmware bytes fully written
        bool loadfwSent = false;       // the MCU may have started erasing
        bool finishSent = false;
        int deviceErrorBytes = 0;      // 'e' seen in replies while streaming (diagnostic)
    };

    struct Platform {
        std::function<std::unique_ptr<McuSerialLink>()> makeSerial; // worker thread
        std::function<std::unique_ptr<McuResetLine>()> makeReset;   // worker thread
        bool useReset = true;
        McuClock *clock = nullptr;
        std::function<void(int)> progress; // percent, called on the worker thread
        std::function<void()> erasing;     // $LOADFW written
    };

    // Original protocol constants.
    static constexpr int SUSPEND_SETTLE_MS     = 200;   // after $CRECDIS, before opening
    static constexpr int RESET_LOW_MS          = 200;
    static constexpr int BOOT_WAIT_MS          = 1000;
    static constexpr int ERASE_TIMEOUT_MS      = 30000; // wait for 'x'
    static constexpr int TRIGGER_TIMEOUT_MS    = 5000;  // wait for 'g'
    static constexpr int CHUNK_SIZE            = 64;
    static constexpr int INTER_CHUNK_DELAY_MS  = 10;
    static constexpr int FINISH_DELAY_MS       = 200;
    // Hardening bounds (host side only).
    static constexpr int OPEN_RETRY_WINDOW_MS  = 2000;
    static constexpr int OPEN_RETRY_STEP_MS    = 200;
    static constexpr int WRITE_TIMEOUT_MS      = 1000;  // per command or block
    static constexpr int READ_SLICE_MS         = 50;
    static constexpr qint64 MAX_FIRMWARE_BYTES = 4 * 1024 * 1024;

    static Report run(const QByteArray &firmware, const Platform &platform);
    static QString resultName(Result result);

private:
    enum class Wait { Received, Timeout, Refused, IoError };
    static Wait waitForByte(McuSerialLink &link, McuClock &clock, char expected, int timeoutMs);
    static bool writeAll(McuSerialLink &link, McuClock &clock, const char *data, qint64 len, int timeoutMs);
};
#endif // BOOTLOADER_H
