#ifndef TERMALINGDETECTORMANAGER_H
#define TERMALINGDETECTORMANAGER_H

#include <QObject>
#include "UnitsUtils/Degree.h"

class TermalingDetectorManager : public QObject
{
    Q_OBJECT
public:
    virtual ~TermalingDetectorManager() {}
    static TermalingDetectorManager & instance()
    {
        static TermalingDetectorManager instance;
        return instance;
    }

    void resetSourceState();
    bool headingAvailable() const { return mHeadingAvailable; }
    bool active() const { return mTermalingActive; }
    int turnIntegralSaturation() const;
    void setTurnIntegralSaturation(int turnIntegralSaturation);

    float turnIntegralDecay() const;
    void setTurnIntegralDecay(float turnIntegralDecay);

    int activeateTreshold() const;
    void setActiveateTreshold(int activeateTreshold);

    int deactivateTreshold() const;
    void setDeactivateTreshold(int deactivateTreshold);

    bool termalingActiveDetectEnable() const;
    void setTermalingActiveDetectEnable(bool termalingActiveDetectEnable);

private:
    explicit TermalingDetectorManager(QObject *parent = nullptr);

    float mLastCourse = 0;
    bool mHeadingAvailable = false;
    float mAbsTurnIntegral = 0;

    int mTurnIntegralSaturation = 150;
    float mTurnIntegralDecay = 3;

    bool mTermalingActive = false;

    int mActiveateTreshold = 100;
    int mDeactivateTreshold = 30;

    bool _termalingActiveDetectEnable = true;

signals:
    // Lifecycle invalidation, never a navigation-producing thermal stop.
    void automaticPageStateInvalidated();
    void termalingStart();
    void termalingStop();

public slots:
    void doHeadingPush(Angle heading);
};

#endif // TERMALINGDETECTORMANAGER_H
