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
    Q_OBJECT
public:
    BatteryRuntime(NmeaParser &parser, FlightDataRouter &router,
                   int64_t timeoutMs = 10000);
    ~BatteryRuntime() override;
    BatteryProvider::Snapshot snapshot() const;
signals:
    // Invalidation hint only: receivers must read the current eligibility gate.
    void batterySnapshotChanged();
private:
    friend struct BatteryRuntimeTestAccess; // deterministic host lifecycle tests
    bool onOwnerThread() const;
    // Negative testNow selects the production ingress clock, after admission.
    void receive(const QString &line, FlightDataRouter::Token token, int64_t testNow = -1);
    void expireAt(int64_t now);
    bool eligible() const;
    void notifyIfChanged();
    void stop();
    QPointer<FlightDataRouter> mRouter;
    BatteryProvider mProvider;
    QTimer mExpiryTimer;
    uint64_t mObservationId = 0; // lifetime sequence, never reset or wrapped
    bool mStopped = false;
    bool mLastEligible = false; // initialized from the actual gate in constructor
    BatteryProvider::Snapshot mLastNotified; // comparison only, never public data
};
#endif
