#ifndef FIRMWAREUPDATECONTROLLER_H
#define FIRMWAREUPDATECONTROLLER_H

#include "Hardware/Bootloader.h"
#include <QElapsedTimer>
#include <QFutureWatcher>
#include <QMetaType>
#include <QObject>
#include <QPair>
#include <QTimer>

// MCU-2A/2B: one Flash Std. operation at a time, application-wide.
//
// Application thread: guard, flight/recording check, $CRECDIS, $CRECEN with bounded
// retries over the existing Cmd reconnect, passive sensor-data check.
// Worker thread: Bootloader::run (serial link, reset line, firmware stream).
//
// "Written" for $CRECDIS/$CRECEN means the command was flushed to the logger's local
// socket; it is not an acknowledgement that the logger released or reopened the port.
// Sensor data after $CRECEN is an operational recovery check only: it never proves that
// the new firmware was installed, and its rate is not a success criterion.
class FirmwareUpdateHost
{
public:
    enum class CommandResult { Written, NotConnected, Uncertain };
    virtual ~FirmwareUpdateHost() {}
    virtual CommandResult suspendSensorLink() = 0; // $CRECDIS
    virtual CommandResult resumeSensorLink() = 0;  // $CRECEN
    virtual QString blockReason() const = 0;       // non-empty: flight or recording active
    virtual Bootloader::Platform platform() = 0;   // factories run on the worker thread
};

class FirmwareUpdateController : public QObject
{
    Q_OBJECT
public:
    enum class Outcome {
        NotStarted,                  // blocked or invalid: sensors untouched
        LoggerSuspendFailed,         // $CRECDIS not written
        InitializationFailed,
        SerialUnavailable,
        HandshakeFailed,
        TransferFailed,
        TransferCompletedUnconfirmed
    };
    enum class SensorState {
        Untouched,                   // no suspension command was written
        Restored,                    // $CRECEN written and sensor data received again
        NotRestored,                 // $CRECEN written, no sensor data within the window
        ResumeNotDelivered           // $CRECEN could not be written within the window
    };
    struct Summary {
        Outcome outcome = Outcome::NotStarted;
        SensorState sensors = SensorState::Untouched;
        QString detail;
        Bootloader::Report transfer;
        int sensorSamples = 0;
    };
    struct Timing {
        int resumeWindowMs = 15000;  // Cmd reconnect back-off is 1-5 s
        int pollMs = 250;
        int sensorWindowMs = 60000;  // MCU restart plus the longest gap seen (GVAR-1B: 6 s)
        int sensorSamplesRequired = 3;
    };

    explicit FirmwareUpdateController(FirmwareUpdateHost &host, QObject *parent = nullptr);
    ~FirmwareUpdateController() override;

    // Reads and validates the firmware before anything is interrupted.
    static bool loadFirmware(const QString &path, QByteArray *firmware, QString *error);
    static bool anyActive();   // application-wide guard
    bool busy() const { return mOwnsGuard; }
    void setTiming(const Timing &timing) { mTiming = timing; }

    // false: another operation is active, nothing done. Otherwise finished() follows,
    // synchronously when the operation is not started.
    bool start(const QByteArray &firmware);

    static QPair<QString, QString> userMessage(const Summary &summary); // caption, message
    static QString outcomeName(Outcome outcome);
    static QString sensorStateName(SensorState state);

public slots:
    void noteSensorSample(); // connect to received sensor data (GVAR)

signals:
    void stageChanged(QString stage);
    void progress(int percent);
    void finished(FirmwareUpdateController::Summary summary);

private slots:
    void workerProgress(int percent);
    void workerFinished();
    void resumeTick();
    void sensorTick();

private:
    void complete(SensorState sensors);
    void beginResume();
    FirmwareUpdateHost &mHost;
    Timing mTiming;
    bool mOwnsGuard = false;
    bool mCounting = false;
    Summary mSummary;
    QFutureWatcher<Bootloader::Report> mWatcher;
    QElapsedTimer mPhase;
    QTimer mResumeTimer, mSensorTimer;
};

Q_DECLARE_METATYPE(FirmwareUpdateController::Summary)

#endif // FIRMWAREUPDATECONTROLLER_H
