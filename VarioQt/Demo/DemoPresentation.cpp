#include "DemoPresentation.h"
#include <limits>

namespace {
bool same(const RawDemoPlayer::Context &a, const RawDemoPlayer::Context &b) {
    return a.origin == b.origin && a.activation == b.activation && a.loop == b.loop
        && a.epoch == b.epoch && a.mode == b.mode && a.valid == b.valid;
}
template<class T> FlightDataFrame::Field<T> recorded(bool valid, const T &value) {
    using F = FlightDataFrame::Field<T>;
    return valid ? F::available(value, FlightDataFrame::Provenance::Recorded) : F::unavailable();
}
}
DemoPresentation::DemoPresentation(FlightDataRouter &router, SourceTransitionCoordinator &coordinator)
    : mRouter(&router), mCoordinator(&coordinator), mHistory(router) {}
DemoPresentation::~DemoPresentation() { stop(); }
bool DemoPresentation::activate() {
    const QPointer<DemoPresentation> alive(this);
    const quint64 serial = mFenceSerial;
    if (mActive || !mRouter || !mCoordinator || !mRouter->coordinates(mCoordinator)
            || mRouter->publicationActive() || mRouter->transitionPending()
            || !mCoordinator->requestBeginDemo() || !alive || !mRouter) return false;
    mToken = mRouter->transitionToken();
    if (serial != mFenceSerial) { stop(); return false; }
    mActive = mToken.origin == FlightSourceOrigin::Demo;
    mContextBound = mSuspended = false; mObservation = 0;
    // Each new worker has its own ordinal space; old workers are retired first.
    mDecoder = RawDemoDecoder(); mContext = RawDemoPlayer::Context();
    return mActive;
}
bool DemoPresentation::synchronize(const RawDemoPlayer::Context &context) {
    if (!mActive || !mRouter || !mCoordinator || !context.valid || context.activation <= mRetiredActivation
            || !mRouter->onOwnerThread() || mRouter->publicationActive()
            || mRouter->transitionPending() || mRouter->transitionToken().origin != FlightSourceOrigin::Demo
            || mRouter->transitionToken().generation != mToken.generation) return false;
    if (same(context,mContext)) return !mSuspended;
    // Validate monotonicity BEFORE invalidating the current presentation.
    auto decoder = mDecoder;
    if (!decoder.synchronize(context)) return false;
    invalidateAudio();
    if (mContextBound) {
        const QPointer<DemoPresentation> alive(this);
        const quint64 serial = mFenceSerial;
        mRouter->retireDemoGeneration(mToken);
        if (!mCoordinator->requestResetDemo() || !alive || !mRouter) return false;
        mToken = mRouter->transitionToken();
        if (serial != mFenceSerial) { stop(); return false; }
    }
    mDecoder = decoder; mContext = context; mContextBound = true; mSuspended = false; mObservation = 0;
    return true;
}
bool DemoPresentation::ready() const {
    return mActive && !mSuspended && mContextBound && mRouter && mRouter->demoPresentationActive()
        && mRouter->transitionToken().generation == mToken.generation;
}
bool DemoPresentation::consume(const RawDemoPlayer::Observation &observation) {
    if (!ready() || mObservation == std::numeric_limits<quint64>::max()) return false;
    const auto result = mDecoder.consume(observation);
    if (result == RawDemoDecoder::Result::Suppressed) return true;
    if (result != RawDemoDecoder::Result::Accepted) { invalidateAudio(); return false; }
    if (observation.kind != RawDemoPlayer::Observation::Kind::Record) return true;
    const auto &s = mDecoder.snapshot();
    using F = FlightDataFrame;
    F::Fields fields;
    fields.position = recorded(s.coordinateValid,F::Position(s.latitude,s.longitude));
    fields.gpsAltitude = recorded(s.gpsAltitudeValid,F::Altitude(s.gpsAltitudeM,F::AltitudeReference::DeviceReportedMsl));
    fields.barometricAltitude = recorded(s.gvarFresh,F::Altitude(s.barometricAltitudeM,F::AltitudeReference::DeviceReportedMsl));
    fields.groundSpeed = recorded(s.speedValid,s.groundSpeedMps);
    fields.course = recorded<double>(s.courseValid,Angle::fromDegrees(s.courseDegrees).value());
    fields.rawVerticalSpeed = recorded(s.gvarFresh,s.verticalSpeedMps);
    fields.hdop = recorded(s.hdopValid,s.hdop);
    fields.geoidSeparation = recorded(s.geoidValid,s.geoidM);
    fields.dynamicPressure = recorded(s.gvarFresh && s.dynamicPressureMbar >= 0,s.dynamicPressureMbar*100.0);
    F::Time time; time.hasSourceElapsedTime = true; time.sourceElapsedTimeMs = s.sourceTimeMs;
    time.hasSourceUtc = s.recordedUtcMs >= 0;
    if (time.hasSourceUtc) time.sourceUtc = QDateTime::fromMSecsSinceEpoch(s.recordedUtcMs,Qt::UTC);
    const F frame(mToken,++mObservation,F::Shape::CompleteOwnship,
        F::Fix(s.fixValid ? F::FixState::Valid : F::FixState::Invalid),fields,time,
        F::Continuity::Unspecified,F::Interval());
    // Sole publication path: never scalar LIVE parser signals or effect handlers.
    const QPointer<DemoPresentation> alive(this);
    const auto context = mContext;
    const bool gvar = observation.family == RawDemoPlayer::Family::Gvar;
    const bool committed = mRouter->submitFrame(frame);
    if (!alive) return committed;
    if (!committed || !mRouter) { invalidateAudio(); return false; }
    if (same(context,mContext) && ready())
        mHistory.accept(mToken,frame.observationId(),context,observation,s);
    if (!alive || !mRouter) return committed;
    const auto stamp = mRouter->frameState().lastCommit;
    if (gvar && same(context,mContext) && audioEligible()
            && mObservation == frame.observationId() && stamp.observationId == frame.observationId()
            && stamp.source.origin == mToken.origin && stamp.source.generation == mToken.generation) {
        mAudioRecord = observation.recordIndex; mAudioRecordValid = true;
        const auto sample = audioState();
        if (mAudioOwner && mAudioPublish) mAudioPublish(sample);
    }
    return true;
}
void DemoPresentation::fence() {
    invalidateAudio();
    ++mFenceSerial;
    mActive = false;
    mRetiredActivation = qMax(mRetiredActivation,mContext.activation);
    if (mRouter) mRouter->retireDemoGeneration(mToken);
    mDecoder = RawDemoDecoder(); mContextBound = false;
    mHistory.reset();
}
void DemoPresentation::suspend() {
    invalidateAudio();
    ++mFenceSerial;
    mSuspended = true;
    if (mRouter) mRouter->retireDemoGeneration(mToken);
    mHistory.reset();
}
bool DemoPresentation::stop() {
    const QPointer<DemoPresentation> alive(this);
    const bool owned = mRouter && mRouter->onOwnerThread()
        && mRouter->transitionToken().origin == FlightSourceOrigin::Demo
        && mRouter->transitionToken().generation == mToken.generation;
    fence();
    return !alive || !owned || (mCoordinator && mCoordinator->requestEndDemo());
}
bool DemoPresentation::audioEligible() const {
    return ready() && mContext.mode == RawDemoPlayer::Mode::Play
        && mDecoder.snapshot().gvarFresh && mDecoder.snapshot().varioAudioEligible;
}

bool DemoPresentation::bindAudio(QObject *owner, std::function<void(const DemoAudioState &)> publish,
                                 std::function<void()> invalidate) {
    if (!owner || mAudioOwner || mActive || !publish || !invalidate || !mRouter
            || !mRouter->onOwnerThread() || owner->thread() != thread()) return false;
    mAudioOwner = owner; mAudioPublish = std::move(publish); mAudioInvalidate = std::move(invalidate);
    return true;
}
void DemoPresentation::invalidateAudio() {
    mAudioRecord = 0; mAudioRecordValid = false;
    if (mAudioOwner && mAudioInvalidate) mAudioInvalidate();
}
DemoAudioState DemoPresentation::audioState() const {
    DemoAudioState s;
    s.source = mToken; s.context = mContext; s.recordIndex = mAudioRecord;
    s.verticalSpeedMps = mDecoder.snapshot().verticalSpeedMps;
    s.eligible = audioEligible() && mAudioRecordValid;
    return s;
}
