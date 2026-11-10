#ifndef FLIGHTDATAROUTER_H
#define FLIGHTDATAROUTER_H
#include <QObject>
#include <QElapsedTimer>
#include <QDateTime>
#include <QMap>
#include <QSet>
#include <QStringList>
#include <QQueue>
class SourceTransitionCoordinator;
#include <QPointer>
#include "FlightAcquisition.h"
#include "FlightDataFrame.h"
#include "FlightDataSession.h"
#include "LiveGpsObservation.h"
#include "NavigationUtils/Coord.h"
#include "UnitsUtils/Speed.h"
#include "UnitsUtils/Height.h"
#include "UnitsUtils/Degree.h"

// Application-thread boundary. Capture Token at acquisition, before queueing.
class FlightDataRouter : public QObject
{
    Q_OBJECT
public:
    using Origin = FlightSourceOrigin;
    using Token = FlightSourceToken;
    enum class Field { Coordinate, Fix, GroundSpeed, Course, SpeedCourse,
                       GpsAltitude, BarometricAltitude, VerticalSpeed,
                       Utc, DynamicPressure, Hdop, Geoid };
    struct Delivery {
        Field field = Field::Fix;
        bool available = false;
        bool valid = false;
        // Coordinate-only: the source validated this observation's own fix,
        // not a carried RMC/data-present or scalar compatibility latch.
        bool navigationFixValid = false;
        Coord coordinate;
        Speed speed;
        Angle course;
        Height height;
        float scalar = 0;
        QDateTime utc; // Source UTC only; never system time for Replay.
        QString dateText, timeText;
        qint64 flightTimeMs = -1;
    };
    // Explicit graph capabilities; neither supplies flight-entry policy.
    // The application singleton remains Disabled until separately wired.
    enum class ReplayPublication { Disabled, IsolatedTestOnly, Production
#ifdef VARIOQT_DESKTOP_IGC
        , DesktopDevelopment
#endif
    };
    explicit FlightDataRouter(FlightDataSession &session, QObject *parent = nullptr,
        ReplayPublication replay = ReplayPublication::Disabled);
    ~FlightDataRouter();
    static FlightDataRouter &instance();
    bool accepts(Token token, Field field) const;
    bool onOwnerThread() const;
    bool publicationActive() const { return mPublicationDepth != 0; }
    bool transitionPending() const { return mTransitionQueued; }
    Token captureLiveReceipt(); // ingress only, before queueing/line assembly
    quint64 liveReceiptSequence() const { return onOwnerThread() ? mReceiptSequence : 0; }
    Token transitionToken() const;
    bool registerResetParticipant(const QString &name, QObject *owner,
                                  std::function<void(Token)> prepare);
    // Explicit startup requirements also detect a participant never registered.
    bool requireResetParticipants(const QStringList &names);
    bool acknowledgeReset(const QString &name, Token token, bool success = true);
    bool publicationOpen() const;
    bool resetFailed() const { return !onOwnerThread() || mResetFailed; }
    bool replayRestorationPending() const { return !onOwnerThread() || mSession.replayRestorationPending(); }
    bool replayDeliveryEnabled() const { return mReplayPublication; }
    ReplayPublication replayCapability() const { return mReplayCapability; }
    bool coordinates(const SourceTransitionCoordinator *coordinator) const {
        return onOwnerThread() && coordinator && mCoordinator == coordinator;
    }
    bool liveSideEffectsAllowed() const;
#ifdef VARIOQT_DESKTOP_IGC
    // Native no-acquisition readiness, not a LIVE freshness/effect grant.
    bool desktopNoDataReady() const;
#endif
    // Calculation permission is source-qualified; it grants no LIVE effects.
    bool flightProcessingAllowed(Token source) const;
    bool submit(Token token, const Delivery &data);
    // true = committed OR retained for deferred, revalidated execution. Typed
    // work never emits scalar data signals or supplies provisional LIVE freshness.
    bool submitFrame(const FlightDataFrame &frame);
    // Owner-thread, restriction only: permanently close this Replay generation
    // and discard its queued frames. Idempotent; no transition/acknowledgement.
    // Only a real source reset clears the latch; old tokens stay inadmissible.
    bool retireReplayGeneration(Token token);
    bool retireDemoGeneration(Token token);
    bool demoPresentationActive() const;
    bool hasDemoHistory() const { return onOwnerThread() && mDemoSeen; }
    struct ObservationStamp {
        Token source;
        quint64 observationId = 0;
        quint64 commitId = 0; // zero means no observation, including after reset
        FlightDataFrame::Time time;
        FlightDataFrame::Continuity continuity = FlightDataFrame::Continuity::Unspecified;
        FlightDataFrame::Interval interval;
    };
    template<class T> struct StampedField {
        FlightDataFrame::Field<T> data = FlightDataFrame::Field<T>::unavailable();
        ObservationStamp stamp;
    };
    // Carried latest state, NOT a sourced observation. Queries return an owned
    // copy, so a retained view cannot change beneath a reentrant reader.
    struct FrameState {
        StampedField<FlightDataFrame::Position> position;
        StampedField<FlightDataFrame::Altitude> gpsAltitude, barometricAltitude;
        StampedField<double> groundSpeed, course, rawVerticalSpeed;
        StampedField<double> hdop, geoidSeparation, dynamicPressure;
        // Measurement availability is not navigational usability. Invalid/unknown
        // fix never authorizes using retained diagnostic position as a good fix.
        FlightDataFrame::Fix fix;
        ObservationStamp fixStamp, lastCommit;
    };
    FrameState frameState() const; // application-thread queries only
    // One application-thread primary projection, bound before typed input and
    // invoked inside the accepted
    // transaction's publication scope. No scalar sample fan-out is implied.
    bool bindPrimaryCompatibility(QObject *owner, std::function<void(const FrameState &)> apply,
                                  std::function<bool()> resumeLiveScalar);
    quint64 commitSequence() const { return mCommitSequence; }
    // Receiver receipt is LIVE-only and independent of fix/sample validity.
    bool noteLiveGpsReceipt(Token token);
    qint64 nowMs() const;
    // Ingress clock remains monotonic across source resets and Replay timelines.
    qint64 liveReceiptNowMs() const { return onOwnerThread() ? mLiveClock.elapsed() : -1; }
    // Completes ONLY a matching active transition with all registered mandatory
    // participants acknowledged. Production Replay capability remains disabled.
    bool markResetComplete(Token token);
    // Confirm the original navigation ingress token after publication unwind.
    bool confirmFresh(Token token);
    bool available(Field field) const;
    bool synchronousResetInProgress() const { return mResetting; }
    QDateTime sourceUtc() const;

signals:
    // Notification only; does not authorize/acknowledge a transition. Exposes
    // the otherwise silent pending-close and completed-reset eligibility edges.
    void publicationEligibilityChanged();
    // Independent of speed, widgets and typed historical frame publication.
    // Invalid/duplicate observations are explicit; inadmissible source tokens
    // never reach this signal. Consumers must retain the original epoch.
    void livePositionObserved(LiveGpsObservation observation);
    void publicationUnwound();
    void liveRestored(quint64 generation); // actual confirmFresh completion only
    void resetAcknowledged();
    void transitionRequestResolved(); // deferred acquisition may retry admission
    void sourceResetRequired(quint64 generation);
    void sourceStateInvalidated(quint64 generation); // synchronous subset only, NOT full completion
    void sourceFieldUnavailable(int field);
    void liveGpsReceiptReceived();
    void fixCoordonateReceived(Coord coord);
    void fixSpeedReceived(Speed speed);
    void fixCourseReceived(Angle course);
    void fixSpeedCourseReceived(Speed speed, Angle course);
    void fixHeightReceived(Height height);
    void varioMslHeightChanged(Height height);
    void varioVerticalSpeedChanged(Speed speed);
    void fixSignalGood(bool good);
    void fixDateTimeStrReceived(QString date, QString time);
    void varioDinamicPressureChanged(float pressure);
    void fixHdopReceived(float hdop);
    void fixGeoidSeparationReceived(float meters);
    void speedSamplePending(qint64 timestampMs, Speed speed);
private:
    static bool platformReplayPublication(ReplayPublication replay);
    static ReplayPublication platformSingletonPublication();
    friend class SourceTransitionCoordinator;
    friend class DemoService;
    friend class PublicationScope;
    bool enterPublication();
    LiveGpsObservation qualifyLivePosition(Token token, const Delivery &data, bool good);
    void leavePublication();
    void reset(quint64 generation);
    bool acceptsFrame(const FlightDataFrame &frame, bool includePending) const;
    bool commitFrame(const FlightDataFrame &frame);
    void scheduleFrameDrain();
    void scheduleFreshConfirmation();
    void drainFrames();
    FrameState mFrameState;
    quint64 mCommitSequence = 0; // router-lifetime monotonic; survives source reset
    QQueue<FlightDataFrame> mPendingFrames;
    bool mFrameDispatching = false, mFrameDrainScheduled = false;
    QPointer<QObject> mPrimaryOwner;
    std::function<void(const FrameState &)> mPrimaryApply;
    std::function<bool()> mResumeLiveScalar;
    struct Participant { QPointer<QObject> owner; std::function<void(Token)> prepare; };
    QMap<QString, Participant> mParticipants;
    QSet<QString> mAcknowledged, mRequired;
    bool mResetFailed = false;
    bool mOwnsSession = false;
    bool mRegistrationFrozen = false;
    bool mTransitionActive = false;
    bool mTransitionAuthorized = false;
    bool mTransitionQueued = false;
    bool mFreshAuthorized = false;
    bool mReplayPublication = false;
    ReplayPublication mReplayCapability = ReplayPublication::Disabled;
    bool mFreshConfirmationScheduled = false;
    bool mReplayRetired = false;
    bool mDemoRestore = false;
    bool mDemoSeen = false;
    int mPublicationDepth = 0;
    quint64 mReceiptSequence = 0, mBoundaryReceipt = 0;
    quint64 mLivePositionSequence = 0, mPositionReceiptHigh = 0;
    qint64 mPositionReceiptMs = -1, mFixSequenceMs = -1;
    int mFixTimeOfDayMs = -1;
    SourceTransitionCoordinator *mCoordinator = nullptr;
    FlightDataSession &mSession;
    std::weak_ptr<char> mSessionLifetime;
    QElapsedTimer mLiveClock;
    qint64 mSourceNow = -1;
    QDateTime mSourceUtc;
    bool mAvailable[12] = {};
    Token mNavigationEvidence;
    bool mNavigationEvidenceValid = false;
    bool mResetComplete = true; // boot LIVE has no fictitious transition
    bool mResetting = false;
};
// Holds the boundary across complete synchronous fan-out, including a sentence.
class PublicationScope {
public:
    explicit PublicationScope(FlightDataRouter &r) : PublicationScope(&r) {}
    explicit PublicationScope(FlightDataRouter *r) : mRouter(r),
        mEntered(r && r->enterPublication()) {}
    ~PublicationScope() { if (mEntered && mRouter) mRouter->leavePublication(); }
    PublicationScope(const PublicationScope &) = delete;
    PublicationScope &operator=(const PublicationScope &) = delete;
private:
    QPointer<FlightDataRouter> mRouter;
    bool mEntered;
};
#endif
