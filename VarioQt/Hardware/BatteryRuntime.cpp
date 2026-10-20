// SPDX-License-Identifier: GPL-3.0-or-later
#include "BatteryRuntime.h"
#include "Nmea/NmeaParser.h"
#include <QCoreApplication>
#include <QThread>
#include <limits>
#include <stdexcept>

BatteryRuntime::BatteryRuntime(NmeaParser &parser, FlightDataRouter &router,
                               int64_t timeoutMs)
    : mRouter(&router), mProvider(timeoutMs)
{
    if (!onOwnerThread() || parser.thread() != thread()
            || !parser.bindFlightRouter(router))
        throw std::logic_error("battery runtime requires the admitted application-thread parser");
    // deliveryToken() is copied synchronously while this original line is active.
    // Never query it from a queued callback or reconstruct the GBAT sentence.
    connect(&parser, &NmeaParser::gpsMessageReceivedInternal, this,
            [this, &parser](const QString &line) {
        if (onOwnerThread()) receive(line, parser.deliveryToken());
    }, Qt::DirectConnection);
    connect(&router, &FlightDataRouter::sourceStateInvalidated, this,
            [this](quint64) {
        if (!mStopped && onOwnerThread()) mProvider.reset(mRouter->liveReceiptNowMs());
    }, Qt::DirectConnection);
    connect(&parser, &QObject::destroyed, this, [this] { stop(); }, Qt::DirectConnection);
    connect(&router, &QObject::destroyed, this, [this] { stop(); }, Qt::DirectConnection);
    if (QCoreApplication::instance())
        connect(QCoreApplication::instance(), &QCoreApplication::aboutToQuit,
                this, [this] { stop(); }, Qt::DirectConnection);
    // One bounded timer, no catch-up sampling/filter updates, no source reads.
    mExpiryTimer.setInterval(1000);
    connect(&mExpiryTimer, &QTimer::timeout, this, [this] {
        if (!mStopped && onOwnerThread()) mProvider.expire(mRouter->liveReceiptNowMs());
    }, Qt::DirectConnection);
    mExpiryTimer.start();
}

BatteryRuntime::~BatteryRuntime()
{
    stop(); // QObject context retirement also cancels all queued delivery to us
}

bool BatteryRuntime::onOwnerThread() const
{
    return QThread::currentThread() == thread() && mRouter
            && mRouter->thread() == thread() && mRouter->onOwnerThread();
}

void BatteryRuntime::receive(const QString &line, FlightDataRouter::Token token)
{
    if (mStopped || !onOwnerThread() || !line.startsWith("$GBAT")) return;
    if (mObservationId == std::numeric_limits<uint64_t>::max()) {
        stop(); // identity exhaustion fails closed; never restart IDs
        return;
    }
    const uint64_t id = ++mObservationId; // per sentence, not per socket read
    // Revalidate immediately before ingestion. No callbacks/queued work occur
    // between this gate and ingest. Fix validity and TRACK are irrelevant.
    if (token.origin != FlightSourceOrigin::Live || !token.receipt
            || token.receipt > mRouter->liveReceiptSequence()
            || mRouter->transitionPending()
            || !mRouter->accepts(token, FlightDataRouter::Field::Fix)) return;
    const auto now = mRouter->liveReceiptNowMs();
    mProvider.ingest(line.toUtf8().toStdString(), token.receivedAtMs, now, id);
}

void BatteryRuntime::stop()
{
    if (mStopped) return;
    mStopped = true;
    mExpiryTimer.stop();
    if (onOwnerThread()) mProvider.reset(mRouter->liveReceiptNowMs());
}

BatteryProvider::Snapshot BatteryRuntime::snapshot() const
{
    if (!onOwnerThread() || mStopped || mRouter->transitionPending() || !mRouter->publicationOpen()
            || mRouter->transitionToken().origin != FlightSourceOrigin::Live)
        return BatteryProvider::Snapshot();
    return mProvider.snapshot();
}
