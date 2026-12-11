#include "Avionics/FlightDataSession.h"
#include "Avionics/FlightDataRouter.h"
#include "TakeoffDetect.h"
#include "AircraftManager.h"
#include "Hardware/TimeManager.h"
#include "Application/VarioQSettings.h"
#include "Nmea/NmeaParserManager.h"
#include <limits>
#include <QThread>
#include <QScopedValueRollback>
#include <utility>
#ifdef VARIOQT_DESKTOP
#include "Desktop/DesktopSimClock.h"
#endif

TakeoffDetect::Evidence TakeoffDetect::evidence() const {
    if (QThread::currentThread() != thread()) return Evidence();
    Evidence value;
    value.known = mLifecycleKnown; value.hasTakenOff = mFlightCycle != 0;
    value.evaluating = mEvaluating; value.flying = mFlying; value.pendingCount = mCount;
    value.flightActive = mFlightActive;
    value.landingPending = mLandingPending; value.landingCompleted = mLandingCompleted;
    value.manualLandingInhibited = mManualLandingInhibited;
    if (mLandingCompleted) {
        const qint64 now = mNow();
        if (mLandingAtMs < 0 || now < mLandingAtMs) value.known = false;
        else value.elapsedSinceLandingMs = now - mLandingAtMs;
    }
    return value;
}

TakeoffDetect::TakeoffDetect(QObject *parent, MonotonicNow now) : QObject(parent), mNow(std::move(now))
{
    mLifecycleClock.start();
    if (!mNow) {
        mNow = [this] {
#ifdef VARIOQT_DESKTOP
            if (DesktopSimClock::instance().isActive())
                return DesktopSimClock::instance().elapsedMs();
#endif
            return mLifecycleClock.elapsed();
        };
    }
    connect(&m1SecondTimer,&QTimer::timeout,this,[this]() {
#ifdef VARIOQT_DESKTOP
        if (DesktopSimClock::instance().isActive()) return;
#endif
        timerTick();
    });
#ifdef VARIOQT_DESKTOP
    connect(&DesktopSimClock::instance(), &DesktopSimClock::advanced, this, [this](qint64 stepMs) {
        mSimTickAccumMs += stepMs;
        while (mSimTickAccumMs >= 1000) {
            mSimTickAccumMs -= 1000;
            timerTick();
        }
    });
#endif
    m1SecondTimer.start(1000);
}

bool TakeoffDetect::flying() const
{
    return mFlying;
}

bool TakeoffDetect::manualLand()
{
    if (!FlightDataSession::instance().allowsFlightSideEffects()
            || !AircraftManager::instance().aircraft.legacyFlightOutputsAllowed()) {
        return false;
    }
    if (!mFlying) {
        return false;
    }
    mCount = 0;
    mFlying = false;
    mManualLandingInhibited = true;
    mRearmRestCount = 0;
    const quint64 landingCycle = mFlightCycle;
    mLandingAtMs = mNow();
    if (mLandingAtMs < 0) mLifecycleKnown = false;
    const QScopedValueRollback<bool> landing(mLandingPending, true);
    emit landed();
    if (mFlightCycle == landingCycle && !mFlying) {
        mFlightActive = false;
        mLandingCompleted = true;
    }
    return true;
}

int TakeoffDetect::flightId() const
{
    return mFlightId;
}

void TakeoffDetect::timerTick()
{
    const auto &source = FlightDataRouter::instance();
    const QScopedValueRollback<bool> evaluating(mEvaluating, true);
    if (!FlightDataSession::instance().allowsFlightSideEffects()
            || !AircraftManager::instance().aircraft.legacyFlightOutputsAllowed()) {
        mCount = 0;
        return;
    }
    if(!TimeManager::instance().dateTimeSet())return;
    Speed speed = AircraftManager::instance().aircraft.speed();
    Speed vSpeed = AircraftManager::instance().aircraft.verticalSpeed();
    if(mFlying)
    {
        // A remembered speed is no evidence of landing: only current GNSS counts.
        if (source.available(FlightDataRouter::Field::Fix)
                && source.available(FlightDataRouter::Field::GroundSpeed)
                && speed.toKilometersPerHour() < 3.0 && qAbs(vSpeed.value()) < 0.5) {
            mCount++;
            if (mCount == mLandLimit) {
                // Glider landed
                mCount = 0;
                mFlying = false;
                const quint64 landingCycle = mFlightCycle;
                mLandingAtMs = mNow();
                if (mLandingAtMs < 0) mLifecycleKnown = false;
                const QScopedValueRollback<bool> landing(mLandingPending, true);
                emit landed();
                if (mFlightCycle == landingCycle && !mFlying) {
                    mFlightActive = false;
                    mLandingCompleted = true;
                    emit automaticLandingCompleted();
                }
            }
        }
        else
        {
            mCount = 0;
        }
    }

    if (!mFlying) {
        if (!source.available(FlightDataRouter::Field::Fix)
                || !source.available(FlightDataRouter::Field::GroundSpeed)
                || !source.available(FlightDataRouter::Field::VerticalSpeed)) {
            mCount = 0;
            mRearmRestCount = 0;
            return;
        }
        if (mManualLandingInhibited) {
            if (NmeaParserManager::instance().gpsDataGood()
                    && speed.toKilometersPerHour() < 3.0
                    && qAbs(vSpeed.value()) < 0.5) {
                mRearmRestCount++;
                if (mRearmRestCount >= mRearmLimit) {
                    mManualLandingInhibited = false;
                    mRearmRestCount = 0;
                }
            } else {
                mRearmRestCount = 0;
            }
            mCount = 0;
            return;
        }
        if (speed.toKilometersPerHour() > 10.0 && NmeaParserManager::instance().gpsDataGood()) {
            mCount++;
            if (mCount == 1) emit takeoffCandidate();
            if (mCount >= mTakeoffLimit && qAbs(vSpeed.value()) > mVSpeedLimit) {
                mCount = 0;
                mFlying = true;
                if (mFlightCycle == std::numeric_limits<quint64>::max()) mLifecycleKnown = false;
                else ++mFlightCycle;
                mFlightActive = true; mLandingCompleted = false;
                mLandingAtMs = -1;
                emit takeoff();

                if (!FlightDataSession::instance().allowsFlightSideEffects()) return;
                VarioQSettings settings;
                mFlightId = settings.value("takeOffThread/flightId",1).toInt();
                mFlightId++;
                if(mFlightId==1000)mFlightId=1;
                settings.setValue("takeOffThread/flightId",mFlightId);

            }
        }
        else
        {
            mCount = 0;
        }
    }
}
