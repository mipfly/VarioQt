#include "DemoAudioAdapter.h"
#include <QCoreApplication>
#include <cmath>
#include <limits>

DemoAudioAdapter::DemoAudioAdapter(DemoService &service, FlightDataRouter &router, VarioAudioInput &input)
    : mService(&service), mRouter(&router), mInput(input) {
    mBound = service.bindAudio(this,[this](const DemoAudioState &s) { receive(s); },[this] { invalidate(); });
    if (!mBound) return;
    connect(&router,&FlightDataRouter::sourceResetRequired,this,[this](quint64) {
        if (!mRouter || !mRouter->onOwnerThread()) return;
        const auto origin = mRouter->transitionToken().origin;
        if (origin == FlightSourceOrigin::Demo) { mOwnedDemo = true; invalidate(); }
        else if (mOwnedDemo) { invalidate(); mOwnedDemo = false; }
        if (origin == FlightSourceOrigin::Replay) mInput.replayBoundary();
    },Qt::DirectConnection);
    connect(&router,&QObject::destroyed,this,[this] { shutdown(); });
    connect(&service,&QObject::destroyed,this,[this] { shutdown(); });
    if (QCoreApplication::instance())
        connect(QCoreApplication::instance(),&QCoreApplication::aboutToQuit,this,[this] { shutdown(); },Qt::DirectConnection);
}
DemoAudioAdapter::~DemoAudioAdapter() { shutdown(); }
void DemoAudioAdapter::invalidate() {
    // Preparing/cancelling a file before DEMO takeover must not mute LIVE.
    if (mBound && (mOwnedDemo || (mRouter && mRouter->onOwnerThread()
            && mRouter->transitionToken().origin == FlightSourceOrigin::Demo))) mInput.invalidateDemo();
}
void DemoAudioAdapter::shutdown() { mRetired = true; if (mBound) mInput.shutdown(); }
bool DemoAudioAdapter::receive(const DemoAudioState &s) {
    if (!mBound || mRetired || !mService || !mRouter || !mRouter->onOwnerThread()) return false;
    const auto current = mService->audioState();
    // An event NEVER grants permission or selects a new context on its own.
    if (!s.eligible || !current.eligible || s.source.origin != FlightSourceOrigin::Demo
            || mRouter->transitionToken().origin != FlightSourceOrigin::Demo
            || s.source.generation != mRouter->transitionToken().generation
            || s.source.generation != current.source.generation
            || s.context.origin != RawDemoPlayer::Origin::Demo || !s.context.valid
            || s.context.mode != RawDemoPlayer::Mode::Play || s.context.mode != current.context.mode
            || s.context.activation != current.context.activation || s.context.loop != current.context.loop
            || s.context.epoch != current.context.epoch || s.recordIndex != current.recordIndex
            || s.verticalSpeedMps != current.verticalSpeedMps
            || !std::isfinite(s.verticalSpeedMps)) return false;
    // Match the LIVE float m/s -> int cm/s scaling, without LIVE TEC/TAS inputs.
    const float cmps = static_cast<float>(s.verticalSpeedMps)*100.0f;
    if (!std::isfinite(cmps) || double(cmps) > std::numeric_limits<int>::max()
            || double(cmps) < std::numeric_limits<int>::min()) { invalidate(); return false; }
    return mInput.publishDemo(s,static_cast<int>(cmps));
}
