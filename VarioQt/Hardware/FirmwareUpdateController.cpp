#include "FirmwareUpdateController.h"
#include <QAtomicInt>
#include <QDebug>
#include <QFile>
#include <QFileInfo>
#include <QPointer>
#include <QtConcurrent/QtConcurrent>

namespace {
QAtomicInt sActive(0);
}

FirmwareUpdateController::FirmwareUpdateController(FirmwareUpdateHost &host, QObject *parent)
    : QObject(parent), mHost(host)
{
    qRegisterMetaType<FirmwareUpdateController::Summary>();
    connect(&mWatcher, &QFutureWatcher<Bootloader::Report>::finished, this, &FirmwareUpdateController::workerFinished);
    mResumeTimer.setSingleShot(true);
    connect(&mResumeTimer, &QTimer::timeout, this, &FirmwareUpdateController::resumeTick);
    connect(&mSensorTimer, &QTimer::timeout, this, &FirmwareUpdateController::sensorTick);
}

FirmwareUpdateController::~FirmwareUpdateController()
{
    // A transfer cannot be abandoned safely; wait for its bounded completion.
    if (mWatcher.isRunning()) mWatcher.waitForFinished();
    if (mOwnsGuard) sActive.storeRelease(0);
}

bool FirmwareUpdateController::anyActive()
{
    return sActive.loadAcquire() != 0;
}

bool FirmwareUpdateController::loadFirmware(const QString &path, QByteArray *firmware, QString *error)
{
    const QFileInfo info(path);
    QString why;
    if (!info.exists() || !info.isFile()) why = tr("File missing");
    else if (info.size() <= 0) why = tr("File empty");
    else if (info.size() > Bootloader::MAX_FIRMWARE_BYTES) why = tr("File too large");
    else {
        QFile file(path); // created, read and closed on the calling (application) thread
        if (!file.open(QIODevice::ReadOnly)) why = tr("File unreadable");
        else {
            const QByteArray data = file.readAll();
            if (file.error() != QFileDevice::NoError || data.size() != info.size()) why = tr("File unreadable");
            else if (firmware) *firmware = data;
        }
    }
    if (error) *error = why;
    if (!why.isEmpty()) qWarning() << "Firmware file" << path << why;
    return why.isEmpty();
}

bool FirmwareUpdateController::start(const QByteArray &firmware)
{
    if (!sActive.testAndSetOrdered(0, 1)) return false;
    mOwnsGuard = true;
    mSummary = Summary();
    mSummary.transfer.firmwareBytes = firmware.size();

    const QString reason = mHost.blockReason();
    if (!reason.isEmpty()) {
        mSummary.detail = reason;
        complete(SensorState::Untouched);
        return true;
    }
    if (firmware.isEmpty() || firmware.size() > Bootloader::MAX_FIRMWARE_BYTES) {
        mSummary.detail = tr("File invalid");
        complete(SensorState::Untouched);
        return true;
    }

    switch (mHost.suspendSensorLink()) {
    case FirmwareUpdateHost::CommandResult::NotConnected:
        mSummary.outcome = Outcome::LoggerSuspendFailed;
        mSummary.detail = QStringLiteral("$CRECDIS not sent: logger command channel unavailable");
        complete(SensorState::Untouched);
        return true;
    case FirmwareUpdateHost::CommandResult::Uncertain:
        // Part or all of $CRECDIS may have reached the logger: restore before reporting.
        mSummary.outcome = Outcome::LoggerSuspendFailed;
        mSummary.detail = QStringLiteral("$CRECDIS transmission uncertain");
        beginResume();
        return true;
    case FirmwareUpdateHost::CommandResult::Written:
        break;
    }

    Bootloader::Platform platform = mHost.platform();
    QPointer<FirmwareUpdateController> self(this);
    platform.progress = [self](int percent) {
        if (self) QMetaObject::invokeMethod(self.data(), "workerProgress", Qt::QueuedConnection, Q_ARG(int, percent));
    };
    emit stageChanged(tr("Busy"));
    mWatcher.setFuture(QtConcurrent::run([firmware, platform]() { return Bootloader::run(firmware, platform); }));
    return true;
}

void FirmwareUpdateController::workerProgress(int percent)
{
    if (mOwnsGuard) emit progress(percent);
}

void FirmwareUpdateController::workerFinished()
{
    mSummary.transfer = mWatcher.result();
    mSummary.detail = mSummary.transfer.detail;
    switch (mSummary.transfer.result) {
    case Bootloader::Result::InitializationFailed: mSummary.outcome = Outcome::InitializationFailed; break;
    case Bootloader::Result::SerialUnavailable: mSummary.outcome = Outcome::SerialUnavailable; break;
    case Bootloader::Result::HandshakeFailed: mSummary.outcome = Outcome::HandshakeFailed; break;
    case Bootloader::Result::TransferFailed: mSummary.outcome = Outcome::TransferFailed; break;
    case Bootloader::Result::TransferCompletedUnconfirmed: mSummary.outcome = Outcome::TransferCompletedUnconfirmed; break;
    }
    beginResume();
}

// $CRECEN on every path after $CRECDIS may have reached the logger. NotConnected or
// Uncertain results are retried while the existing Cmd link recovers, within a window.
void FirmwareUpdateController::beginResume()
{
    emit stageChanged(tr("Restoring"));
    mPhase.start();
    resumeTick();
}

void FirmwareUpdateController::resumeTick()
{
    const auto result = mHost.resumeSensorLink();
    if (result == FirmwareUpdateHost::CommandResult::Written) {
        emit stageChanged(tr("Sensors?"));
        mSummary.sensorSamples = 0;
        mCounting = true;
        mPhase.start();
        mSensorTimer.start(mTiming.pollMs);
        return;
    }
    qWarning() << "$CRECEN" << (result == FirmwareUpdateHost::CommandResult::Uncertain ? "uncertain" : "not sent");
    if (mPhase.elapsed() >= mTiming.resumeWindowMs) {
        complete(SensorState::ResumeNotDelivered);
        return;
    }
    mResumeTimer.start(mTiming.pollMs);
}

void FirmwareUpdateController::noteSensorSample()
{
    if (mCounting) ++mSummary.sensorSamples;
}

void FirmwareUpdateController::sensorTick()
{
    if (mSummary.sensorSamples >= mTiming.sensorSamplesRequired) complete(SensorState::Restored);
    else if (mPhase.elapsed() >= mTiming.sensorWindowMs) complete(SensorState::NotRestored);
}

void FirmwareUpdateController::complete(SensorState sensors)
{
    mCounting = false;
    mSensorTimer.stop();
    mResumeTimer.stop();
    mSummary.sensors = sensors;
    qWarning() << "Firmware update:" << outcomeName(mSummary.outcome) << sensorStateName(sensors)
               << mSummary.detail << "sent" << mSummary.transfer.bytesStreamed << "of"
               << mSummary.transfer.firmwareBytes << "samples" << mSummary.sensorSamples;
    mOwnsGuard = false;
    sActive.storeRelease(0);
    emit finished(mSummary);
}

QString FirmwareUpdateController::outcomeName(Outcome outcome)
{
    switch (outcome) {
    case Outcome::NotStarted: return QStringLiteral("not-started");
    case Outcome::LoggerSuspendFailed: return QStringLiteral("logger-suspend-failed");
    case Outcome::InitializationFailed: return QStringLiteral("initialization-failed");
    case Outcome::SerialUnavailable: return QStringLiteral("serial-unavailable");
    case Outcome::HandshakeFailed: return QStringLiteral("handshake-failed");
    case Outcome::TransferFailed: return QStringLiteral("transfer-failed");
    case Outcome::TransferCompletedUnconfirmed: return QStringLiteral("transfer-completed-unconfirmed");
    }
    return QString();
}

QString FirmwareUpdateController::sensorStateName(SensorState state)
{
    switch (state) {
    case SensorState::Untouched: return QStringLiteral("untouched");
    case SensorState::Restored: return QStringLiteral("restored");
    case SensorState::NotRestored: return QStringLiteral("not-restored");
    case SensorState::ResumeNotDelivered: return QStringLiteral("resume-not-delivered");
    }
    return QString();
}

// Short texts for the Warning popup: caption = what happened to the firmware transfer,
// message = state of sensor communication (or why nothing was started).
QPair<QString, QString> FirmwareUpdateController::userMessage(const Summary &summary)
{
    QString caption;
    switch (summary.outcome) {
    case Outcome::NotStarted: return qMakePair(tr("Not started"), summary.detail);
    case Outcome::LoggerSuspendFailed: caption = tr("Not started"); break;
    case Outcome::InitializationFailed: caption = tr("Init failed"); break;
    case Outcome::SerialUnavailable: caption = tr("Serial error"); break;
    case Outcome::HandshakeFailed: caption = tr("No MCU reply"); break;
    case Outcome::TransferFailed: caption = tr("Transfer failed"); break;
    case Outcome::TransferCompletedUnconfirmed:
        caption = summary.transfer.deviceErrorBytes ? tr("Sent, MCU error") : tr("Sent, unconfirmed");
        break;
    }
    QString message;
    switch (summary.sensors) {
    case SensorState::Untouched: message = tr("Logger offline"); break;
    case SensorState::Restored: message = tr("Sensors OK"); break;
    case SensorState::NotRestored: message = tr("No sensor data"); break;
    case SensorState::ResumeNotDelivered: message = tr("Logger not resumed"); break;
    }
    return qMakePair(caption, message);
}
