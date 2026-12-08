#ifndef FLIGHTACQUISITION_H
#define FLIGHTACQUISITION_H
#include <QByteArray>
#include <QMetaType>
#include <QString>
#include <QObject>

// Value identity captured at ingress, never reconstructed by a queued consumer.
enum class FlightSourceOrigin { Live, Replay, Demo };
struct FlightSourceToken {
    FlightSourceOrigin origin;
    quint64 generation;
    qint64 receivedAtMs = -1;
    quint64 receipt = 0; // Application-thread ingress sequence; 0 = legacy boot only.
    FlightSourceToken(FlightSourceOrigin o = FlightSourceOrigin::Live,
                      quint64 g = 0, quint64 r = 0, qint64 at = -1)
        : origin(o), generation(g), receivedAtMs(at), receipt(r) {}
};
// Physical ingress of a line; consumers that must not mix receivers filter on it.
enum class FlightIngress : quint8 { Unspecified, Receiver, Vario, External };
struct FlightAcquisitionItem {
    FlightSourceToken token;
    QString line;
    FlightIngress channel;
    FlightAcquisitionItem(FlightSourceToken t = FlightSourceToken(), const QString &l = QString(),
                          FlightIngress c = FlightIngress::Unspecified)
        : token(t), line(l), channel(c) {}
};
Q_DECLARE_METATYPE(FlightAcquisitionItem)

// Stamp the subscription epoch into the callback itself. Qt may deliver an
// already queued callback after disconnect; it must retain the old epoch.
template<class Sender, class Receiver, class Handler, class... Args>
QMetaObject::Connection connectAcquisitionEpoch(Sender *sender, void (Sender::*signal)(Args...),
        Receiver *receiver, FlightSourceToken epoch, Handler handler,
        Qt::ConnectionType connection = Qt::DirectConnection) {
    return QObject::connect(sender, signal, receiver,
        [epoch, handler](Args... args) { handler(epoch, args...); }, connection);
}

// Shared socket/BLE line framing. Retire an unfinished old sentence through its
// next newline; its suffix must never become a new-generation sentence.
class AcquisitionLineBuffer {
public:
    void retire() { mDiscard = mDiscard || !mBytes.isEmpty(); mBytes.clear(); }
    void append(const QByteArray &bytes) { mBytes += bytes; }
    bool empty() const { return mBytes.isEmpty(); }
    bool takeLine(QByteArray &line) {
        int n;
        while ((n = mBytes.indexOf('\n')) >= 0) {
            line = mBytes.left(n + 1); mBytes.remove(0, n + 1);
            if (mDiscard) { mDiscard = false; continue; }
            return true;
        }
        // Keep only the boundary state while discarding, not an unbounded suffix.
        if (mDiscard) mBytes.clear();
        return false;
    }
private:
    QByteArray mBytes;
    bool mDiscard = false;
};
#endif
