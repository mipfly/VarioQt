#include "Ui/SettingsHoldController.h"
#include <utility>

SettingsHoldController::SettingsHoldController(EligibleCheck eligible,
                                               QObject *parent,
                                               MonotonicNow now)
    : QObject(parent)
    , mEligible(std::move(eligible))
    , mNow(std::move(now))
{
    mClock.start();
    if (!mNow) {
        mNow = [this]() { return mClock.elapsed(); };
    }
    mTimer.setSingleShot(true);
    connect(&mTimer, &QTimer::timeout, this, &SettingsHoldController::evaluate);
}

bool SettingsHoldController::isEligible() const
{
    return mEligible && mEligible();
}

void SettingsHoldController::onSettingsDown()
{
    if (mRequireRelease || mArmed || !isEligible()) {
        return;
    }
    mArmed = true;
    mTriggered = false;
    mPressedAtMs = mNow();
    mTimer.start(int(kThresholdMs));
}

bool SettingsHoldController::onSettingsShortPress()
{
    const bool suppress = isEligible() || mArmed || mRequireRelease;
    if (mArmed) {
        mArmed = false;
        mTimer.stop();
    }
    return suppress;
}

bool SettingsHoldController::onSettingsLongPress()
{
    return isEligible() || mArmed || mRequireRelease;
}

void SettingsHoldController::onSettingsReleased()
{
    mArmed = false;
    mTimer.stop();
    mTriggered = false;
    mRequireRelease = false;
}

void SettingsHoldController::cancel()
{
    mArmed = false;
    mTimer.stop();
}

bool SettingsHoldController::evaluate()
{
    if (!mArmed || mTriggered) {
        return false;
    }
    if (!isEligible()) {
        cancel();
        return false;
    }
    const qint64 elapsed = mNow() - mPressedAtMs;
    if (elapsed < kThresholdMs) {
        const qint64 remaining = kThresholdMs - elapsed;
        if (!mTimer.isActive()) {
            mTimer.start(int(remaining > 0 ? remaining : 1));
        }
        return false;
    }
    mArmed = false;
    mTimer.stop();
    mTriggered = true;
    mRequireRelease = true;
    emit holdConfirmed();
    return true;
}
