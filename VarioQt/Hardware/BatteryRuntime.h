// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef BATTERY_RUNTIME_H
#define BATTERY_RUNTIME_H
#include <QObject>
#include <QPointer>
#include <QTimer>
#include "BatteryProvider.h"
#include "Avionics/FlightDataRouter.h"
class NmeaParser;

// One HardwareManager-owned instance. All operations stay on the application
// thread. Source identity is the existing merged LIVE ingress, not a UART ID.
class BatteryRuntime final : public QObject
{
public:
    BatteryRuntime(NmeaParser &parser, FlightDataRouter &router,
                   int64_t timeoutMs = 10000);
    ~BatteryRuntime() override;
    BatteryProvider::Snapshot snapshot() const;
private:
    bool onOwnerThread() const;
    void receive(const QString &line, FlightDataRouter::Token token);
    void stop();
    QPointer<FlightDataRouter> mRouter;
    BatteryProvider mProvider;
    QTimer mExpiryTimer;
    uint64_t mObservationId = 0; // lifetime sequence, never reset or wrapped
    bool mStopped = false;
};
#endif
