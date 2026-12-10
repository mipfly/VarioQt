#include "Bootloader.h"
#include <QDebug>
#include <QElapsedTimer>
#include <QThread>
#include <QtSerialPort/QSerialPort>

// ---------------------------------------------------------------------------
// Monotonic clock
// ---------------------------------------------------------------------------

namespace {
QElapsedTimer &steadyOrigin()
{
    static QElapsedTimer origin;
    if (!origin.isValid()) origin.start();
    return origin;
}
}

qint64 SteadyMcuClock::nowMs()
{
    return steadyOrigin().elapsed();
}

void SteadyMcuClock::sleepMs(int ms)
{
    if (ms > 0) QThread::msleep(ms);
}

// ---------------------------------------------------------------------------
// QSerialPort link. Blocking API only: the worker thread runs no event loop.
// ---------------------------------------------------------------------------

namespace {
class QtMcuSerialLink : public McuSerialLink
{
public:
    explicit QtMcuSerialLink(const QString &portName) { mPort.setPortName(portName); }
    ~QtMcuSerialLink() override { close(); }

    bool open() override
    {
        mPort.setBaudRate(QSerialPort::Baud115200);
        mPort.setDataBits(QSerialPort::Data8);
        mPort.setParity(QSerialPort::NoParity);
        mPort.setStopBits(QSerialPort::OneStop);
        mPort.setFlowControl(QSerialPort::NoFlowControl);
        if (mPort.open(QIODevice::ReadWrite)) return true;
        mError = mPort.errorString();
        mPort.clearError();
        return false;
    }

    bool clear() override
    {
        return mPort.isOpen() && mPort.clear(QSerialPort::AllDirections);
    }

    qint64 write(const char *data, qint64 len, int timeoutMs) override
    {
        if (!mPort.isOpen()) return fail(QStringLiteral("port not open"));
        if (mPort.write(data, len) != len) return fail(mPort.errorString());
        // The whole block is now owned by QSerialPort: from here a shortfall is a
        // failure, never a partial count, so the caller cannot send it twice.
        QElapsedTimer elapsed;
        elapsed.start();
        while (mPort.bytesToWrite() > 0) {
            const qint64 left = timeoutMs - elapsed.elapsed();
            if (left <= 0) return fail(QStringLiteral("write not drained in time"));
            if (!mPort.waitForBytesWritten(int(left)) && mPort.bytesToWrite() > 0) {
                if (mPort.error() == QSerialPort::TimeoutError)
                    return fail(QStringLiteral("write not drained in time"));
                return fail(mPort.errorString());
            }
        }
        return len;
    }

    QByteArray read(int timeoutMs) override
    {
        if (!mPort.isOpen()) { fail(QStringLiteral("port not open")); return QByteArray(); }
        if (mPort.bytesAvailable() == 0 && !mPort.waitForReadyRead(qMax(0, timeoutMs))) {
            const QSerialPort::SerialPortError error = mPort.error();
            if (error == QSerialPort::TimeoutError) mPort.clearError();
            else if (error != QSerialPort::NoError) fail(mPort.errorString());
            return QByteArray();
        }
        return mPort.readAll();
    }

    bool failed() const override { return mFailed; }
    QString errorString() const override { return mError; }

    void close() override
    {
        if (mPort.isOpen()) mPort.close();
    }

private:
    qint64 fail(const QString &why)
    {
        mFailed = true;
        mError = why;
        return -1;
    }
    QSerialPort mPort;
    bool mFailed = false;
    QString mError;
};

// Closes the link on every return path; the reset line, declared before it, is
// released afterwards (the original closed the port before deleting the GPIO).
struct LinkCloser {
    McuSerialLink *link = nullptr;
    ~LinkCloser() { if (link) link->close(); }
};
}

std::unique_ptr<McuSerialLink> makeQtMcuSerialLink(const QString &portName)
{
    return std::unique_ptr<McuSerialLink>(new QtMcuSerialLink(portName));
}

// ---------------------------------------------------------------------------
// Protocol helpers
// ---------------------------------------------------------------------------

bool Bootloader::writeAll(McuSerialLink &link, McuClock &clock, const char *data, qint64 len, int timeoutMs)
{
    const qint64 deadline = clock.nowMs() + timeoutMs;
    qint64 done = 0;
    while (done < len) {
        const qint64 left = deadline - clock.nowMs();
        if (left <= 0) return false;
        const qint64 n = link.write(data + done, len - done, int(left));
        if (n < 0 || link.failed()) return false;
        if (n == 0) { clock.sleepMs(1); continue; }
        done += n;
    }
    return true;
}

// Waits for 'expected' until a fixed monotonic deadline. Other bytes are discarded but
// never extend the wait; a received 'e' is a refusal (original semantics). The discard
// count is also bounded by twice the line rate, so a source that returns bytes without
// time passing still terminates.
Bootloader::Wait Bootloader::waitForByte(McuSerialLink &link, McuClock &clock, char expected, int timeoutMs)
{
    const qint64 deadline = clock.nowMs() + timeoutMs;
    const qint64 maxDiscard = 2 * (115200 / 10) * (qint64(timeoutMs) / 1000 + 1);
    qint64 discarded = 0;
    for (;;) {
        const qint64 left = deadline - clock.nowMs();
        if (left <= 0) break;
        const QByteArray in = link.read(int(qMin<qint64>(left, READ_SLICE_MS)));
        if (link.failed()) return Wait::IoError;
        for (char ch : in) {
            if (ch == expected) return Wait::Received;
            if (ch == 'e') return Wait::Refused;
        }
        discarded += in.size();
        if (discarded > maxDiscard) break;
    }
    if (discarded) qDebug() << "Bootloader: discarded" << discarded << "bytes waiting for" << expected;
    return Wait::Timeout;
}

QString Bootloader::resultName(Result result)
{
    switch (result) {
    case Result::InitializationFailed: return QStringLiteral("initialization-failed");
    case Result::SerialUnavailable: return QStringLiteral("serial-unavailable");
    case Result::HandshakeFailed: return QStringLiteral("handshake-failed");
    case Result::TransferFailed: return QStringLiteral("transfer-failed");
    case Result::TransferCompletedUnconfirmed: return QStringLiteral("transfer-completed-unconfirmed");
    }
    return QString();
}

// ---------------------------------------------------------------------------
// run — the complete operation on the worker thread
// ---------------------------------------------------------------------------

Bootloader::Report Bootloader::run(const QByteArray &firmware, const Platform &platform)
{
    Report report;
    report.firmwareBytes = firmware.size();
    auto finish = [&report](Result result, const QString &detail) {
        report.result = result;
        report.detail = detail;
        qDebug() << "Bootloader:" << resultName(result) << detail
                 << report.bytesStreamed << "of" << report.firmwareBytes << "bytes";
        return report;
    };

    if (!platform.clock || !platform.makeSerial)
        return finish(Result::InitializationFailed, QStringLiteral("platform incomplete"));
    if (firmware.isEmpty() || firmware.size() > MAX_FIRMWARE_BYTES)
        return finish(Result::InitializationFailed, QStringLiteral("firmware size invalid"));
    McuClock &clock = *platform.clock;

    // 1. Reset line: high, then output (original constructor order).
    std::unique_ptr<McuResetLine> reset;
    if (platform.useReset) {
        if (platform.makeReset) reset = platform.makeReset();
        if (!reset) return finish(Result::InitializationFailed, QStringLiteral("reset line unavailable"));
        reset->prepare();
    }

    // 2. Let the logger release the port, then open it (bounded retries).
    clock.sleepMs(SUSPEND_SETTLE_MS);
    std::unique_ptr<McuSerialLink> link = platform.makeSerial();
    if (!link) return finish(Result::InitializationFailed, QStringLiteral("serial link unavailable"));
    LinkCloser closer;
    closer.link = link.get();
    const qint64 openDeadline = clock.nowMs() + OPEN_RETRY_WINDOW_MS;
    while (!link->open()) {
        if (clock.nowMs() + OPEN_RETRY_STEP_MS > openDeadline)
            return finish(Result::SerialUnavailable, QStringLiteral("open: ") + link->errorString());
        clock.sleepMs(OPEN_RETRY_STEP_MS);
    }

    // 3. Hardware reset, MCU boot.
    if (reset) {
        reset->set(0);
        clock.sleepMs(RESET_LOW_MS);
        link->clear();
        reset->set(1);
        clock.sleepMs(BOOT_WAIT_MS);
    }
    link->clear();
    if (link->failed()) return finish(Result::SerialUnavailable, link->errorString());

    // 4. $LOADFW -> 'x' (partition erase).
    if (platform.erasing) platform.erasing();
    static const char loadfw[] = "$LOADFW\r\n";
    if (!writeAll(*link, clock, loadfw, 9, WRITE_TIMEOUT_MS))
        return finish(Result::SerialUnavailable, QStringLiteral("$LOADFW not written: ") + link->errorString());
    report.loadfwSent = true;
    switch (waitForByte(*link, clock, 'x', ERASE_TIMEOUT_MS)) {
    case Wait::Received: break;
    case Wait::Timeout: return finish(Result::HandshakeFailed, QStringLiteral("no 'x' after $LOADFW"));
    case Wait::Refused: return finish(Result::HandshakeFailed, QStringLiteral("'e' after $LOADFW"));
    case Wait::IoError: return finish(Result::SerialUnavailable, QStringLiteral("read: ") + link->errorString());
    }

    // 5. 't' -> 'g'.
    link->clear();
    if (!writeAll(*link, clock, "t", 1, WRITE_TIMEOUT_MS))
        return finish(Result::SerialUnavailable, QStringLiteral("'t' not written: ") + link->errorString());
    switch (waitForByte(*link, clock, 'g', TRIGGER_TIMEOUT_MS)) {
    case Wait::Received: break;
    case Wait::Timeout: return finish(Result::HandshakeFailed, QStringLiteral("no 'g' after 't'"));
    case Wait::Refused: return finish(Result::HandshakeFailed, QStringLiteral("'e' after 't'"));
    case Wait::IoError: return finish(Result::SerialUnavailable, QStringLiteral("read: ") + link->errorString());
    }

    // 6. Stream the file: 64-byte blocks, 10 ms after each, replies not awaited.
    const qint64 size = firmware.size();
    int lastPercent = -1;
    for (qint64 pos = 0; pos < size; ) {
        const qint64 n = qMin<qint64>(CHUNK_SIZE, size - pos);
        if (!writeAll(*link, clock, firmware.constData() + pos, n, WRITE_TIMEOUT_MS))
            return finish(Result::TransferFailed,
                          QStringLiteral("block at %1 not written: %2").arg(pos).arg(link->errorString()));
        pos += n;
        report.bytesStreamed = pos;
        const QByteArray replies = link->read(0); // discard; count refusals for diagnostics
        if (link->failed())
            return finish(Result::TransferFailed, QStringLiteral("read: ") + link->errorString());
        report.deviceErrorBytes += replies.count('e');
        const int percent = int((pos * 100) / size);
        if (percent != lastPercent && platform.progress) platform.progress(percent);
        lastPercent = percent;
        clock.sleepMs(INTER_CHUNK_DELAY_MS);
    }

    // 7. Finish marker.
    clock.sleepMs(FINISH_DELAY_MS);
    if (!writeAll(*link, clock, "f", 1, WRITE_TIMEOUT_MS))
        return finish(Result::TransferFailed, QStringLiteral("finish marker not written: ") + link->errorString());
    report.finishSent = true;
    return finish(Result::TransferCompletedUnconfirmed,
                  report.deviceErrorBytes ? QStringLiteral("MCU sent 'e' during transfer")
                                          : QStringLiteral("no final acknowledgement exists"));
}
