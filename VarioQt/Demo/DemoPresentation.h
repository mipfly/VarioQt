#ifndef DEMOPRESENTATION_H
#define DEMOPRESENTATION_H
#include "RawDemoDecoder.h"
#include "DemoAudioState.h"
#include "DemoFlightHistory.h"
#include "Avionics/SourceTransitionCoordinator.h"

// Application-thread adapter into the existing typed primary model. Contexts
// come from the owned worker, never from an observation or a LIVE subscription.
class DemoPresentation : public QObject {
public:
    DemoPresentation(FlightDataRouter &router, SourceTransitionCoordinator &coordinator);
    ~DemoPresentation();
    bool activate();
    bool synchronize(const RawDemoPlayer::Context &context);
    bool ready() const;
    bool consume(const RawDemoPlayer::Observation &observation);
    void suspend(); // fence immediately while a worker transport command resolves
    void fence(); // immediate restriction; safe even inside a publication callback
    bool stop(); // source transition can be deferred until publication unwinds
    bool audioEligible() const;
    DemoAudioState audioState() const;
    bool bindAudio(QObject *owner, std::function<void(const DemoAudioState &)> publish,
                   std::function<void()> invalidate);
    DemoFlightHistory &history() { return mHistory; }
    FlightSourceToken token() const { return mToken; }
private:
    QPointer<FlightDataRouter> mRouter;
    QPointer<SourceTransitionCoordinator> mCoordinator;
    DemoFlightHistory mHistory;
    RawDemoDecoder mDecoder;
    RawDemoPlayer::Context mContext;
    FlightSourceToken mToken;
    void invalidateAudio();
    QPointer<QObject> mAudioOwner;
    std::function<void(const DemoAudioState &)> mAudioPublish;
    std::function<void()> mAudioInvalidate;
    quint64 mAudioRecord = 0;
    bool mAudioRecordValid = false;
    quint64 mObservation = 0;
    quint64 mRetiredActivation = 0;
    quint64 mFenceSerial = 0;
    bool mActive = false, mContextBound = false, mSuspended = false;
};
#endif
