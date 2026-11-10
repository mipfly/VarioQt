#include "VarioAudioInput.h"

namespace {
bool same(const DemoAudioState &a, const DemoAudioState &b) {
    return a.source.origin == b.source.origin && a.source.generation == b.source.generation
        && a.context.activation == b.context.activation && a.context.loop == b.context.loop
        && a.context.epoch == b.context.epoch && a.context.mode == b.context.mode;
}
}
VarioAudioInput::Snapshot VarioAudioInput::snapshot() const {
    std::lock_guard<std::mutex> lock(mMutex); return mValue;
}
bool VarioAudioInput::publishDemo(const DemoAudioState &s, int cmps) {
    std::lock_guard<std::mutex> lock(mMutex);
    if (mShutdown.load() || mFailed.load() || !s.eligible || s.source.origin != FlightSourceOrigin::Demo
            || !s.context.valid || s.context.mode != RawDemoPlayer::Mode::Play) return false;
    if (same(s,mValue.identity) && s.recordIndex <= mValue.identity.recordIndex) return false;
    if (mValue.mode != Mode::Demo || !same(s,mValue.identity)) mValue.revision = ++mRevision;
    mValue.mode = Mode::Demo; mValue.cmps = cmps; mValue.identity = s;
    mDemoRestore.store(true); return true;
}
void VarioAudioInput::invalidateDemo() {
    // Restrict worker tickets before waiting for the bounded metadata lock.
    ++mRevision;
    std::lock_guard<std::mutex> lock(mMutex);
    mValue.revision = ++mRevision; mValue.mode = Mode::Blocked; mValue.cmps = 0;
    mDemoRestore.store(true);
}
void VarioAudioInput::freshLive() {
    std::lock_guard<std::mutex> lock(mMutex);
    if (mShutdown.load()) return;
    if (mValue.mode != Mode::Live) mValue.revision = ++mRevision;
    mValue.mode = Mode::Live; mDemoRestore.store(false);
}
void VarioAudioInput::replayBoundary() { mDemoRestore.store(false); }
void VarioAudioInput::failDemo() { mFailed.store(true); invalidateDemo(); }
void VarioAudioInput::shutdown() { mShutdown.store(true); invalidateDemo(); }
bool VarioAudioInput::current(const Snapshot &s) const {
    return !mShutdown.load() && s.revision == mRevision.load()
        && (s.mode != Mode::Demo || !mFailed.load());
}
void VarioAudioInput::setDemoVolume(int percent) { mDemoVolume.store(qBound(0,percent,100)); }
