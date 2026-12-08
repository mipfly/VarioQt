#ifndef SETTINGSHOLDCONTROLLER_H
#define SETTINGSHOLDCONTROLLER_H

#include <QElapsedTimer>
#include <QObject>
#include <QTimer>
#include <functional>

class SettingsHoldController : public QObject
{
    Q_OBJECT
public:
    static constexpr qint64 kThresholdMs = 3000;
    using MonotonicNow = std::function<qint64()>;
    using EligibleCheck = std::function<bool()>;

    explicit SettingsHoldController(EligibleCheck eligible,
                                    QObject *parent = nullptr,
                                    MonotonicNow now = MonotonicNow());

    void onSettingsDown();
    // Returns true when short press must be suppressed (during active LIVE flight
    // or while awaiting physical release after a hold).
    bool onSettingsShortPress();
    // Returns true when the 1s SysGpio long-press must be suppressed.
    bool onSettingsLongPress();
    void onSettingsReleased();
    void cancel();
    bool evaluate();

    bool isArmed() const { return mArmed; }
    bool requiresRelease() const { return mRequireRelease; }
    bool wasTriggered() const { return mTriggered; }

signals:
    void holdConfirmed();

private:
    bool isEligible() const;

    EligibleCheck mEligible;
    MonotonicNow mNow;
    QElapsedTimer mClock;
    QTimer mTimer;
    bool mArmed = false;
    bool mTriggered = false;
    bool mRequireRelease = false;
    qint64 mPressedAtMs = -1;
};

#endif // SETTINGSHOLDCONTROLLER_H
