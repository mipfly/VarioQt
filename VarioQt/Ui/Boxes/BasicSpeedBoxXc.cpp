#include "BasicSpeedBox.h"
#include "Avionics/LiveXcSession.h"
#include <QPointer>
#include <QThread>
#include <QTimer>
#include <QVariant>
#include <cmath>

void BasicSpeedBox::bindLiveXcSession(LiveXcSession *session)
{
    Q_ASSERT(!session || session->thread() == thread());
    if (property("xcBound").toBool()) return;
    setProperty("xcBound", true);
    setUnit("km/h");
    const QString title = caption();
    const QPointer<LiveXcSession> owner(session);
    const auto refresh = [this, owner, title] {
        if (!owner) {
            setValue("--");
            setCaption(title);
            setToolTip(tr("XC session unavailable"));
            return;
        }
        const auto v = owner->value();
        const auto completeness = v.lastAttempt.calculation.completeness;
        const bool approximate = completeness == XcOptimization::Completeness::ExactCandidateSet;
        const bool interrupted = completeness == XcOptimization::Completeness::Interrupted;
        const bool warning = v.calculationFailed || v.inputExhausted || v.storageFailed || v.clockFailed;
        // Existing caption rendering supplies a visible warning on button-only
        // devices. Tooltip details are supplemental, not the only indication.
        setCaption(title + (warning ? "!" : v.stale || interrupted ? "*" : approximate ? "~" : ""));
        if (v.available && std::isfinite(v.metersPerSecond) && v.metersPerSecond >= 0) {
            setNumericState(v.metersPerSecond * 3.6);
            setValue(QString::number(v.metersPerSecond * 3.6, 'f', 0));
        } else
            setValue("--");
        QStringList status;
        if (!v.available) status << tr("Unavailable");
        if (v.stale) status << tr("Stale retained result");
        if (!v.gpsAvailable) status << tr("GPS coverage unavailable");
        if (v.hadOutage) status << tr("Track contains GPS interruptions");
        if (approximate) status << tr("Latest attempt: approximate candidate-set search");
        if (interrupted) status << tr("Latest attempt: interrupted");
        if (v.calculationFailed) status << tr("Latest attempt: failed");
        if (v.lastAttempt.startupFailed) status << tr("Worker startup unconfirmed");
        if (v.inputExhausted) status << tr("Input history exhausted; retained prefix only");
        if (v.storageFailed) status << tr("History storage failed");
        if (v.clockFailed) status << tr("Monotonic clock unavailable");
        status << tr("Latest attempt revision %1/%2; cutoff ID %3; stop reason %4")
                      .arg(v.resultRevision).arg(v.revision)
                      .arg(v.lastAttempt.calculation.observationCutoffId)
                      .arg(int(v.lastAttempt.calculation.stopReason));
        status << tr("Retained route distance %1 m; elapsed %2 ms")
                      .arg(v.route.scoringDistanceMeters, 0, 'f', 1).arg(v.elapsedFlightMs);
        setToolTip(status.join("\n"));
    };
    auto *timer = new QTimer(this);
    connect(timer, &QTimer::timeout, this, refresh);
    if (session) {
        connect(session, &LiveXcSession::updated, this, refresh);
        connect(session, &QObject::destroyed, this, refresh);
    }
    timer->start(500); // Same numeric refresh cadence as AvgGndSpeed.
    refresh();
}
