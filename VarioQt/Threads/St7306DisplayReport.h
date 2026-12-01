#ifndef ST7306DISPLAYREPORT_H
#define ST7306DISPLAYREPORT_H

#include <QMetaObject>
#include <QObject>
#include <QString>
#include <QtDebug>

#include <atomic>
#include <cstdint>

/* Reporting from the ST7306 display thread (Threads/Fb2SPIThread).

   The application may install a Qt message handler that forwards every
   message to Bluetooth debug clients (Connectivity/BtServerManager), which
   writes to QBluetoothSocket objects owned by the main thread. A qDebug or
   qWarning issued on the display thread would run that handler, and so the
   socket writes, on the wrong thread. The display thread therefore never
   calls the Qt logging functions itself: it posts the finished text to the
   driver object, which lives on the main thread, and the message is emitted
   there by the event loop. Posting allocates one event per message, so it is
   used only for initialisation results and rate-limited exceptional
   conditions, never per frame. Messages posted after the main event loop
   has returned are not delivered. */
namespace St7306 {

inline void emitReport(QtMsgType type, const QString &text)
{
    if (type == QtWarningMsg)
        qWarning().noquote() << text;
    else
        qDebug().noquote() << text;
}

inline void postReport(QObject *owner, QtMsgType type, const QString &text)
{
    QMetaObject::invokeMethod(owner, [type, text]() { emitReport(type, text); }, Qt::QueuedConnection);
}

/* postReport with a bound on messages waiting for the main thread: when the
   main thread is late and `maxPending` are already queued, further messages
   are dropped and counted, and the count is added to the next message that
   is queued. Must be owned by `owner` (queued calls to a destroyed owner are
   discarded by Qt, so they never touch a destroyed reporter). */
class BoundedReporter {
public:
    explicit BoundedReporter(QObject *owner, int maxPending = 16) : mOwner(owner), mMaxPending(maxPending) {}

    // Returns false if the message was dropped.
    bool post(QtMsgType type, const QString &text)
    {
        if (mPending.fetch_add(1) >= mMaxPending) {
            mPending.fetch_sub(1);
            mDropped.fetch_add(1);
            return false;
        }
        const uint32_t dropped = mDropped.exchange(0);
        const QString message = dropped ? QString("%1 [%2 earlier display messages dropped]").arg(text).arg(dropped) : text;
        std::atomic<int> *pending = &mPending;
        QMetaObject::invokeMethod(mOwner, [type, message, pending]() {
            pending->fetch_sub(1);
            emitReport(type, message);
        }, Qt::QueuedConnection);
        return true;
    }

    int pending() const { return mPending.load(); }
    uint32_t dropped() const { return mDropped.load(); }

private:
    QObject *mOwner;
    const int mMaxPending;
    std::atomic<int> mPending{0};
    std::atomic<uint32_t> mDropped{0};
};

} // namespace St7306

#endif // ST7306DISPLAYREPORT_H
