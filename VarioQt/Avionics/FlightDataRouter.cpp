#include "FlightDataRouter.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <QThread>
#include <QCoreApplication>
#include <QTimer>
#ifdef VARIOQT_DESKTOP
#include "Desktop/DesktopSimClock.h"
#endif

FlightDataRouter::FlightDataRouter(FlightDataSession &session, QObject *parent, ReplayPublication replay)
    : QObject(parent), mReplayPublication(
        platformReplayPublication(replay) ||
        replay == ReplayPublication::Production
        || (replay == ReplayPublication::IsolatedTestOnly && &session != &FlightDataSession::instance())),
        mReplayCapability(mReplayPublication ? replay : ReplayPublication::Disabled),
        mSession(session), mSessionLifetime(session.mLifetime)
{
    qRegisterMetaType<LiveGpsObservation>();
    if (session.mEverBound || session.generation() != 0
            || session.state() != FlightDataSession::State::Live) return;
    // No implicit reattachment or treating a transitioned session as boot LIVE.
    session.mEverBound = true;
    session.mBoundaryOwner = this; mOwnsSession = true;
    mLiveClock.start();
    mSession.setSourceResetHook([this](quint64 generation) { reset(generation); });
    mSession.setBoundaryGuards([this] { return onOwnerThread() && mTransitionAuthorized
        && !publicationActive() && !mResetting; },
        [this] { return onOwnerThread() && mFreshAuthorized && !publicationActive(); });
    connect(this, &FlightDataRouter::publicationUnwound, this,
            [this] { scheduleFrameDrain(); scheduleFreshConfirmation(); });
    connect(this, &FlightDataRouter::transitionRequestResolved, this,
            [this] { scheduleFrameDrain(); scheduleFreshConfirmation(); });
}
FlightDataRouter::~FlightDataRouter() {
    if (mOwnsSession && !mSessionLifetime.expired()) {
        mSession.mBoundaryRetired.store(true); // stays closed even after callbacks are removed
        mSession.setSourceResetHook({}); mSession.setBoundaryGuards({}, {});
        mSession.mBoundaryOwner = nullptr;
    }
}
FlightDataRouter &FlightDataRouter::instance()
{
    static FlightDataRouter *router = new FlightDataRouter(FlightDataSession::instance(), nullptr,
                                                         platformSingletonPublication());
    return *router;
}
bool FlightDataRouter::accepts(Token token, Field field) const
{
    if (!onOwnerThread() || !publicationOpen()) return false;
    if (static_cast<int>(field) < 0 || static_cast<int>(field) >= 12) return false;
    if (token.generation != mSession.generation()) return false;
    if (token.origin == Origin::Live && mTransitionActive
            && (token.receipt <= mBoundaryReceipt || token.receipt > mReceiptSequence)) return false;
    if (mTransitionActive)
        for (const Participant &p : mParticipants) if (!p.owner) return false;
    const bool physical = field == Field::DynamicPressure || field == Field::Hdop
            || field == Field::Geoid;
    if (token.origin == Origin::Replay)
        return mReplayPublication && mSession.isReplay() && !physical;
    if (token.origin == Origin::Demo) return mSession.isDemo();
    return token.origin == Origin::Live && !mSession.isReplay() && !mSession.isDemo();
}
bool FlightDataRouter::noteLiveGpsReceipt(Token token)
{
    if (!onOwnerThread()) return false;
    if (token.origin != Origin::Live || !accepts(token, Field::Fix)) return false;
    PublicationScope scope(*this);
    emit liveGpsReceiptReceived();
    return true;
}
bool FlightDataRouter::liveSideEffectsAllowed() const
{
    return onOwnerThread() && publicationOpen() && mSession.allowsFlightSideEffects();
}
bool FlightDataRouter::flightProcessingAllowed(Token source) const
{
    return accepts(source, Field::Fix);
}
qint64 FlightDataRouter::nowMs() const
{
    if (!mOwnsSession || mSessionLifetime.expired()) return -1;
    if (mSession.isReplay() || mSession.isDemo()) return mSourceNow;
#ifdef VARIOQT_DESKTOP
    if (DesktopSimClock::instance().isActive()) return DesktopSimClock::instance().elapsedMs();
#endif
    return mLiveClock.elapsed();
}
QDateTime FlightDataRouter::sourceUtc() const
{
    return mOwnsSession && !mSessionLifetime.expired() ? mSourceUtc : QDateTime();
}
void FlightDataRouter::reset(quint64 generation)
{
    Q_ASSERT(QThread::currentThread() == thread());
    Q_ASSERT(!mResetting);
    const QPointer<FlightDataRouter> alive(this);
    mResetting = true;
    mRegistrationFrozen = true;
    mTransitionActive = true;
    mBoundaryReceipt = mReceiptSequence;
    mAcknowledged.clear();
    mResetFailed = false;
    mReplayRetired = false; // actual new generation only, never a no-op Begin
    std::fill(mAvailable, mAvailable + 12, false);
    mSourceNow = -1;
    mNavigationEvidence = Token();
    mNavigationEvidenceValid = false;
    mPositionReceiptHigh = 0; mPositionReceiptMs = -1;
    mFixSequenceMs = -1; mFixTimeOfDayMs = -1;
    mSourceUtc = QDateTime();
    mDemoRestore = mDemoRestore || mSession.isDemo();
    mDemoSeen = mDemoSeen || mSession.isDemo();
    mFrameState = FrameState();
    mPendingFrames.clear(); // retire queued observations before reset fan-out
    mResetComplete = false;
    emit sourceResetRequired(generation);
    if (!alive || !onOwnerThread()) return;
    const Token token = transitionToken();
    const auto participants = mParticipants; // keep callback storage alive during retirement
    for (const Participant &participant : participants) {
        if (participant.owner) participant.prepare(token);
        if (!alive || !onOwnerThread()) return;
    }
    emit sourceStateInvalidated(generation);
    if (!alive) return;
    mResetting = false;
    // Full worker/time/frame barrier remains unsatisfied; no acknowledgement here.
}
bool FlightDataRouter::available(Field field) const
{
    if (!mOwnsSession || mSessionLifetime.expired()) return false;
    const int i = static_cast<int>(field);
    return i >= 0 && i < 12 && mAvailable[i];
}
bool FlightDataRouter::markResetComplete(Token token)
{
    if (!onOwnerThread() || publicationActive() || mResetting || !mTransitionActive || mResetComplete
            || token.generation != mSession.generation()
            || token.origin != transitionToken().origin || mParticipants.isEmpty()
            || mResetFailed || mAcknowledged.size() != mRequired.size()) return false;
    for (const QString &name : mRequired)
        if (!mParticipants.contains(name) || !mParticipants[name].owner) return false;
    mResetComplete = true;
    scheduleFreshConfirmation();
    emit publicationEligibilityChanged(); // no member access after direct fan-out
    return true;
}
bool FlightDataRouter::confirmFresh(Token token)
{
    if (!onOwnerThread() || publicationActive() || token.origin != Origin::Live
            || !accepts(token, Field::Fix) || !mResetComplete
            || mSession.state() != FlightDataSession::State::LiveWaitingForFreshData
            || token.generation != mSession.generation()) return false;
    // The GGA position and its intrinsic valid fix share this original ingress
    // identity. Optional speed/course/UTC/pressure/vario are not prerequisites.
    const qint64 now = nowMs();
    if (transitionPending() || !mNavigationEvidenceValid
            || !mAvailable[static_cast<int>(Field::Coordinate)]
            || token.receipt != mNavigationEvidence.receipt
            || token.receivedAtMs != mNavigationEvidence.receivedAtMs
            || token.receipt <= mBoundaryReceipt || token.receivedAtMs < 0
            || token.receivedAtMs > now
            || now - token.receivedAtMs > 2000) return false; // existing confirmation-age policy only
    mFreshAuthorized = true;
    const bool confirmed = mSession.confirmFreshLiveData(token.generation);
    mFreshAuthorized = false;
    if (confirmed) { mDemoRestore = false; emit liveRestored(token.generation); }
    return confirmed;
}
bool FlightDataRouter::submit(Token token, const Delivery &d)
{
    if (!accepts(token, d.field)) return false;
    // Scalar fan-out cannot replace primary authority while a typed notification
    // is visiting direct receivers (including nested event processing).
    if (mPrimaryApply && mFrameDispatching) return false;
    // A bound compatibility graph only accepts typed historical data. The old
    // isolated scalar Replay harness remains available on unbound routers.
    if (token.origin == Origin::Demo || (token.origin == Origin::Replay && mPrimaryApply)) return false;
    PublicationScope scope(*this);
    const QPointer<FlightDataRouter> alive(this);
    if (token.origin == Origin::Live && mResumeLiveScalar) {
        const auto resume = mResumeLiveScalar;
        const bool handedOff = resume(); // silent, BEFORE legacy signal fan-out
        if (!alive || !onOwnerThread()) return false;
        if (handedOff) {
            // Scalar authority retires the typed carried fields too. Preserve
            // admission ordinals: a later partial frame cannot resurrect them.
            const auto lastCommit = mFrameState.lastCommit;
            mFrameState = FrameState();
            mFrameState.lastCommit = lastCommit;
            mSourceUtc = QDateTime();
            mAvailable[static_cast<int>(Field::Utc)] = false;
        }
    }
    if (token.origin == Origin::Replay) {
        if (d.flightTimeMs < 0 || (mSourceNow >= 0 && d.flightTimeMs < mSourceNow)) return false;
        mSourceNow = d.flightTimeMs;
    }
    bool good = d.available && d.valid;
    switch (d.field) {
    case Field::Coordinate:
        good = good && d.coordinate.isValid()
                && std::isfinite(d.coordinate.getLat().toDouble())
                && std::isfinite(d.coordinate.getLon().toDouble())
                && std::abs(d.coordinate.getLat().toDouble()) <= 90
                && std::abs(d.coordinate.getLon().toDouble()) <= 180;
        break;
    case Field::Utc:
        if (token.origin == Origin::Replay) good = good && d.utc.isValid();
        break;
    case Field::GroundSpeed: good = good && std::isfinite(d.speed.value()) && d.speed.value() >= 0; break;
    case Field::VerticalSpeed: good = good && std::isfinite(d.speed.value()); break;
    case Field::Course: good = good && std::isfinite(d.course.value()); break;
    case Field::SpeedCourse: good = good && std::isfinite(d.speed.value())
            && d.speed.value() >= 0 && std::isfinite(d.course.value()); break;
    case Field::GpsAltitude: case Field::BarometricAltitude: good = good && std::isfinite(d.height.value()); break;
    case Field::DynamicPressure: case Field::Hdop: case Field::Geoid: good = good && std::isfinite(d.scalar); break;
    default: break;
    }
    const int i = static_cast<int>(d.field);
    // Keep the legacy LIVE string event path even for malformed date/time text,
    // but never qualify its invalid QDateTime as authoritative civil time.
    const bool authoritative = good && (d.field != Field::Utc || d.utc.isValid());
    mAvailable[i] = authoritative;
    // Revoke BEFORE notification. A nested invalidation must not be overwritten
    // when the outer callback returns. Missing speed's legacy fixSignalGood(false)
    // is not an actual fix-invalid observation and does not cancel navigation.
    if (d.field == Field::Coordinate || (d.field == Field::Fix && !good)) {
        mNavigationEvidenceValid = false;
        if (token.origin == Origin::Live && token.receipt >= mNavigationEvidence.receipt) {
            mNavigationEvidence = token; // retain the receipt watermark even on invalidation
            mNavigationEvidenceValid = d.field == Field::Coordinate && authoritative
                && d.navigationFixValid && token.receipt > mBoundaryReceipt
                && token.receivedAtMs >= 0;
        }
    }
    if (token.origin == Origin::Live && (d.field == Field::Coordinate || (d.field == Field::Fix && !good))) {
        const auto observation = qualifyLivePosition(token,d,good);
        emit livePositionObserved(observation);
        if (!alive || !onOwnerThread()) return false;
    }
    if (!good) {
        if (d.field == Field::Utc) mSourceUtc = QDateTime();
        emit sourceFieldUnavailable(i);
        if (!alive || !onOwnerThread()) return false;
        if (d.field == Field::GroundSpeed || d.field == Field::Course) {
            mAvailable[static_cast<int>(Field::SpeedCourse)] = false;
        }
        if (d.field == Field::GroundSpeed) emit fixSignalGood(false);
        if (d.field == Field::Fix) {
            for (Field f : {Field::Coordinate, Field::GroundSpeed, Field::Course,
                            Field::SpeedCourse, Field::GpsAltitude}) {
                mAvailable[static_cast<int>(f)] = false;
            }
            emit fixSignalGood(false);
        }
        return true; // accepted absence, never fabricate a default value
    }
    switch (d.field) {
    case Field::Coordinate: emit fixCoordonateReceived(d.coordinate); break;
    case Field::Fix: emit fixSignalGood(true); break;
    case Field::GroundSpeed:
        emit speedSamplePending(nowMs(), d.speed);
        if (!alive || !onOwnerThread()) return false;
        emit fixSpeedReceived(d.speed); break;
    case Field::Course: emit fixCourseReceived(d.course); break;
    case Field::SpeedCourse: emit fixSpeedCourseReceived(d.speed, d.course); break;
    case Field::GpsAltitude: emit fixHeightReceived(d.height); break;
    case Field::BarometricAltitude: emit varioMslHeightChanged(d.height); break;
    case Field::VerticalSpeed: emit varioVerticalSpeedChanged(d.speed); break;
    case Field::Utc:
        mSourceUtc = d.utc.isValid() ? d.utc : QDateTime();
        if (token.origin == Origin::Live) emit fixDateTimeStrReceived(d.dateText, d.timeText);
        break;
    case Field::DynamicPressure: emit varioDinamicPressureChanged(d.scalar); break;
    case Field::Hdop: emit fixHdopReceived(d.scalar); break;
    case Field::Geoid: emit fixGeoidSeparationReceived(d.scalar); break;
    }
    return true;
}

LiveGpsObservation FlightDataRouter::qualifyLivePosition(Token token, const Delivery &d, bool good)
{
    using S = LiveGpsObservation::Status;
    LiveGpsObservation o; o.source=token;
#ifdef VARIOQT_DESKTOP
    o.publishedAtMs = DesktopSimClock::instance().isActive() ? DesktopSimClock::instance().elapsedMs() : mLiveClock.elapsed();
#else
    o.publishedAtMs=mLiveClock.elapsed();
#endif
    if (mLivePositionSequence==std::numeric_limits<quint64>::max()) { o.status=S::IdentityExhausted; return o; }
    o.observationId=++mLivePositionSequence;
    if (!liveSideEffectsAllowed() || transitionPending()) { o.status=S::SourceUnavailable; return o; }
    if (!token.receipt || token.receipt>mReceiptSequence || token.receipt<=mBoundaryReceipt
        || token.receivedAtMs<0 || token.receivedAtMs>o.publishedAtMs) return o;
    if (token.receipt<mPositionReceiptHigh || token.receivedAtMs<mPositionReceiptMs) {
        o.status=S::OutOfOrder; return o;
    }
    mPositionReceiptHigh=token.receipt; mPositionReceiptMs=token.receivedAtMs;
    if (o.publishedAtMs-token.receivedAtMs>2000) { o.status=S::Stale; return o; }
    if (d.field==Field::Fix || !d.navigationFixValid) { o.status=S::InvalidFix; return o; }
    if (!good) { o.status=S::InvalidCoordinate; return o; }
    if (!d.coordinate.hasSnaptime()) { o.status=S::MissingFixTime; return o; }
    const int time=d.coordinate.snaptime().msecsSinceStartOfDay();
    qint64 delta=time-mFixTimeOfDayMs;
    if (mFixTimeOfDayMs>=0) {
        if (time==mFixTimeOfDayMs) { o.status=S::Duplicate; return o; }
        if (mFixTimeOfDayMs>=18*3600000 && time<=6*3600000) delta+=24*3600000;
        if (delta<=0 || delta>12*3600000) { o.status=S::OutOfOrder; return o; }
    }
    if (mFixTimeOfDayMs>=0 && mFixSequenceMs>std::numeric_limits<qint64>::max()-delta) {
        o.status=S::OutOfOrder; return o;
    }
    mFixSequenceMs=mFixTimeOfDayMs<0 ? time : mFixSequenceMs+delta;
    mFixTimeOfDayMs=time; o.fixSequenceTimeMs=mFixSequenceMs;
    o.latitudeDegrees=d.coordinate.getLat().toDouble(); o.longitudeDegrees=d.coordinate.getLon().toDouble();
    o.status=S::Qualified; return o;
}

bool FlightDataRouter::onOwnerThread() const {
    return mOwnsSession && !mSessionLifetime.expired() && QThread::currentThread() == thread()
        && (!QCoreApplication::instance() || thread() == QCoreApplication::instance()->thread());
}
bool FlightDataRouter::enterPublication() {
    if (!onOwnerThread() || mResetting) return false;
    ++mPublicationDepth; return true;
}
void FlightDataRouter::leavePublication() {
    if (!onOwnerThread() || mPublicationDepth <= 0) return;
    if (--mPublicationDepth == 0) emit publicationUnwound();
}
FlightDataRouter::Token FlightDataRouter::captureLiveReceipt() {
    if (!onOwnerThread()) return {Origin::Live, std::numeric_limits<quint64>::max()};
#ifdef VARIOQT_DESKTOP
    const qint64 t = DesktopSimClock::instance().isActive() ? DesktopSimClock::instance().elapsedMs() : mLiveClock.elapsed();
    return {Origin::Live, mSession.generation(), ++mReceiptSequence, t};
#else
    return {Origin::Live, mSession.generation(), ++mReceiptSequence, mLiveClock.elapsed()};
#endif
}
FlightDataRouter::Token FlightDataRouter::transitionToken() const {
    if (!onOwnerThread()) return {Origin::Live, std::numeric_limits<quint64>::max()};
    return {mSession.isDemo() ? Origin::Demo : mSession.isReplay() ? Origin::Replay : Origin::Live, mSession.generation()};
}
bool FlightDataRouter::registerResetParticipant(const QString &name, QObject *owner,
                                               std::function<void(Token)> prepare) {
    if (!onOwnerThread() || mRegistrationFrozen || name.isEmpty() || !owner || !prepare
            || owner->thread() != thread() || mParticipants.contains(name)) return false;
    mParticipants.insert(name, {owner, prepare}); mRequired.insert(name); return true;
}
bool FlightDataRouter::acknowledgeReset(const QString &name, Token token, bool success) {
    if (!onOwnerThread() || !mTransitionActive || mResetComplete || mResetFailed
            || token.generation != mSession.generation() || token.origin != transitionToken().origin
            || !mParticipants.contains(name) || !mParticipants[name].owner
            || mAcknowledged.contains(name)) return false;
    if (!success) { mResetFailed = true; return false; }
    mAcknowledged.insert(name); emit resetAcknowledged(); return true;
}

bool FlightDataRouter::requireResetParticipants(const QStringList &names) {
    if (!onOwnerThread() || mRegistrationFrozen || names.contains(QString())) return false;
    for (const QString &name : names) mRequired.insert(name);
    return true;
}
bool FlightDataRouter::publicationOpen() const {
    if (!mOwnsSession || mSessionLifetime.expired() || !mResetComplete || mResetting || mResetFailed || mReplayRetired) return false;
    if (mTransitionActive)
        for (const QString &name : mRequired)
            if (!mParticipants.contains(name) || !mParticipants[name].owner) return false;
    return true;
}

bool FlightDataRouter::retireReplayGeneration(Token token) {
    if (!onOwnerThread() || token.origin != Origin::Replay || !mSession.isReplay()
            || token.generation != mSession.generation()) return false;
    // No callbacks: closure and FIFO retirement precede any End request. Every
    // accepted queued frame in a Replay session belongs to this generation;
    // LIVE admission is already closed by the existing source contract.
    mReplayRetired = true;
    mPendingFrames.clear();
    return true;
}

FlightDataRouter::FrameState FlightDataRouter::frameState() const
{
    Q_ASSERT(QThread::currentThread() == thread());
    return mOwnsSession && !mSessionLifetime.expired() ? mFrameState : FrameState();
}

bool FlightDataRouter::bindPrimaryCompatibility(QObject *owner,
        std::function<void(const FrameState &)> apply, std::function<bool()> resumeLiveScalar)
{
    if (!onOwnerThread() || publicationActive() || mResetting || mCommitSequence || mPrimaryApply
            || !owner || owner->thread() != thread() || !apply || !resumeLiveScalar) return false;
    mPrimaryOwner = owner;
    mPrimaryApply = std::move(apply);
    mResumeLiveScalar = std::move(resumeLiveScalar);
    return true;
}

bool FlightDataRouter::acceptsFrame(const FlightDataFrame &frame, bool includePending) const
{
    using F = FlightDataFrame;
    if (!frame.isValid() || !flightProcessingAllowed(frame.source()) || transitionPending()
            || (mPrimaryApply && (!mPrimaryOwner
                || (frame.source().origin == Origin::Live && !liveSideEffectsAllowed())))
            || mCommitSequence == std::numeric_limits<quint64>::max()) return false;
    // Explicit absence is not a physical measurement. Reuse the existing
    // historical rejection policy ONLY for available physical fields.
    if ((frame.fields().dynamicPressure.value() && !accepts(frame.source(), Field::DynamicPressure))
            || (frame.fields().hdop.value() && !accepts(frame.source(), Field::Hdop))
            || (frame.fields().geoidSeparation.value() && !accepts(frame.source(), Field::Geoid))) return false;
    quint64 lastId = mFrameState.lastCommit.observationId;
    qint64 previousTime = mSourceNow;
    if (includePending && !mPendingFrames.isEmpty()) {
        const F &tail = mPendingFrames.back();
        lastId = tail.observationId();
        if (tail.source().origin != Origin::Live)
            previousTime = std::max(previousTime, tail.time().sourceElapsedTimeMs);
    }
    if (frame.observationId() <= lastId) return false;
    if (frame.source().origin != Origin::Live) {
        const qint64 next = frame.time().sourceElapsedTimeMs;
        if (previousTime >= 0 && next < previousTime) return false;
        // Interval endpoints belong to the producer's measurement window, not
        // necessarily adjacent router commits. Do not invent a join policy.
        // Equal source timestamps may update measurements, never new duration.
        if (frame.interval().supplied && next == previousTime) return false;
    }
    return true;
}

namespace {
template<class T> void applyFrameField(FlightDataRouter::StampedField<T> &target,
        const FlightDataFrame::Field<T> &input, const FlightDataRouter::ObservationStamp &stamp)
{
    if (input.state() == FlightDataFrame::FieldState::NotSupplied) return;
    target.data = input;
    target.stamp = stamp;
}
}

bool FlightDataRouter::commitFrame(const FlightDataFrame &frame)
{
    if (!acceptsFrame(frame, false)) return false;
    FrameState candidate = mFrameState;
    ObservationStamp stamp;
    stamp.source = frame.source(); stamp.observationId = frame.observationId();
    stamp.commitId = mCommitSequence + 1; stamp.time = frame.time();
    stamp.continuity = frame.continuity(); stamp.interval = frame.interval();
    const auto &fields = frame.fields();
    applyFrameField(candidate.position, fields.position, stamp);
    applyFrameField(candidate.gpsAltitude, fields.gpsAltitude, stamp);
    applyFrameField(candidate.barometricAltitude, fields.barometricAltitude, stamp);
    applyFrameField(candidate.groundSpeed, fields.groundSpeed, stamp);
    applyFrameField(candidate.course, fields.course, stamp);
    applyFrameField(candidate.rawVerticalSpeed, fields.rawVerticalSpeed, stamp);
    applyFrameField(candidate.hdop, fields.hdop, stamp);
    applyFrameField(candidate.geoidSeparation, fields.geoidSeparation, stamp);
    applyFrameField(candidate.dynamicPressure, fields.dynamicPressure, stamp);
    if (frame.fix().supplied) { candidate.fix = frame.fix(); candidate.fixStamp = stamp; }
    candidate.lastCommit = stamp;
    const auto apply = mPrimaryApply; // own callback storage BEFORE mutation
    // No callbacks occur between installation of state, clock and identity.
    // Compatibility runs only after installation, within this same scope;
    // legacy scalar data signals remain silent for typed transactions.
    PublicationScope publication(*this);
    mFrameState = candidate;
    mCommitSequence = stamp.commitId;
    if (frame.source().origin != Origin::Live) mSourceNow = frame.time().sourceElapsedTimeMs;
    if (frame.source().origin == Origin::Demo) {
        const bool fix = candidate.fix.supplied && candidate.fix.state == FlightDataFrame::FixState::Valid;
        mAvailable[int(Field::Fix)] = fix;
        mAvailable[int(Field::Coordinate)] = fix && candidate.position.data.value();
        mAvailable[int(Field::GroundSpeed)] = fix && candidate.groundSpeed.data.value();
        mAvailable[int(Field::Course)] = fix && candidate.course.data.value();
        mAvailable[int(Field::SpeedCourse)] = mAvailable[int(Field::GroundSpeed)] && mAvailable[int(Field::Course)];
        mAvailable[int(Field::GpsAltitude)] = fix && candidate.gpsAltitude.data.value();
        mAvailable[int(Field::BarometricAltitude)] = candidate.barometricAltitude.data.value();
        mAvailable[int(Field::VerticalSpeed)] = candidate.rawVerticalSpeed.data.value();
        mAvailable[int(Field::DynamicPressure)] = candidate.dynamicPressure.data.value();
        mAvailable[int(Field::Hdop)] = fix && candidate.hdop.data.value();
        mAvailable[int(Field::Geoid)] = fix && candidate.geoidSeparation.data.value();
    }
    mSourceUtc = frame.time().hasSourceUtc ? frame.time().sourceUtc : QDateTime();
    mAvailable[static_cast<int>(Field::Utc)] = frame.time().hasSourceUtc;
    mNavigationEvidenceValid = false; // typed input never supplies scalar LIVE navigation evidence
    // Own the callable and snapshot across direct receivers deleting/resetting
    // this router. The primary model stages before its sole safe notification.
    if (apply) apply(candidate);
    return true;
}

bool FlightDataRouter::submitFrame(const FlightDataFrame &frame)
{
    if (!acceptsFrame(frame, true)) return false;
    if (publicationActive() || mFrameDispatching || !mPendingFrames.isEmpty()) {
        if (frame.source().origin == Origin::Demo && mPendingFrames.size() >= 64) return false;
        mPendingFrames.enqueue(frame); // own the immutable value, never restamp
        scheduleFrameDrain();
        return true;
    }
    const QPointer<FlightDataRouter> alive(this);
    mFrameDispatching = true;
    const bool committed = commitFrame(frame);
    // publicationUnwound is direct: it can retire this boundary/its owner.
    if (!alive) return committed;
    mFrameDispatching = false;
    scheduleFrameDrain();
    return committed;
}

void FlightDataRouter::scheduleFrameDrain()
{
    if (!onOwnerThread() || mFrameDrainScheduled || mFrameDispatching
            || publicationActive() || transitionPending() || mPendingFrames.isEmpty()) return;
    mFrameDrainScheduled = true;
    QTimer::singleShot(0, this, [this] {
        mFrameDrainScheduled = false;
        drainFrames();
    });
}

void FlightDataRouter::drainFrames()
{
    if (!onOwnerThread() || mFrameDispatching || publicationActive()
            || transitionPending() || mPendingFrames.isEmpty()) return;
    const FlightDataFrame frame = mPendingFrames.dequeue();
    const QPointer<FlightDataRouter> alive(this);
    mFrameDispatching = true;
    commitFrame(frame); // full current-epoch/policy/time/identity revalidation
    if (!alive) return;
    mFrameDispatching = false;
    scheduleFrameDrain();
}

void FlightDataRouter::scheduleFreshConfirmation() {
    // Explicit production wiring only. Isolated tests retain manual confirmation
    // and intentionally withheld barriers; the application singleton is Disabled.
    if ((mReplayCapability != ReplayPublication::Production && !mDemoRestore) || !onOwnerThread() || !mCoordinator
        || mFreshConfirmationScheduled || !mResetComplete || !mNavigationEvidenceValid
        || mSession.state() != FlightDataSession::State::LiveWaitingForFreshData) return;
    mFreshConfirmationScheduled = true;
    const auto token = mNavigationEvidence; // original ingress, never restamped
    QTimer::singleShot(0, this, [this,token] {
        mFreshConfirmationScheduled = false;
        if (!onOwnerThread() || !mCoordinator) return;
        // Use the latest original evidence if another real observation coalesced.
        // A reset retires the queued generation rather than borrowing new data.
        if (token.generation != mSession.generation()) {
            scheduleFreshConfirmation();
            return;
        }
        confirmFresh(mNavigationEvidence);
    });
}

bool FlightDataRouter::demoPresentationActive() const
{
    return onOwnerThread() && mSession.isDemo() && publicationOpen() && !transitionPending();
}
bool FlightDataRouter::retireDemoGeneration(Token token)
{
    if (!onOwnerThread() || token.origin != Origin::Demo || !mSession.isDemo()
            || token.generation != mSession.generation()) return false;
    mReplayRetired = true; // shared publication fence, reset by a real boundary only
    mPendingFrames.clear();
    return true;
}
