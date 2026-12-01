#ifndef ST7306DISPLAYREPORT_H
#define ST7306DISPLAYREPORT_H

#include <QMetaObject>
#include <QObject>
#include <QString>
#include <QtDebug>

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

inline void postReport(QObject *owner, QtMsgType type, const QString &text)
{
    QMetaObject::invokeMethod(owner, [type, text]() {
        if (type == QtWarningMsg)
            qWarning().noquote() << text;
        else
            qDebug().noquote() << text;
    }, Qt::QueuedConnection);
}

} // namespace St7306

#endif // ST7306DISPLAYREPORT_H
