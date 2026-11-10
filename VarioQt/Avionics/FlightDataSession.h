#ifndef FLIGHTDATASESSION_H
#define FLIGHTDATASESSION_H

#include <QtGlobal>
#include <atomic>
#include <functional>
#include <memory>

class FlightDataRouter;

// Runtime isolation only: no playback, clock, data injection or persistence.
// Mutations and entry checks belong to the application thread. Generation and
// mode/effect queries are atomic for audio/airspace workers; producers revalidate
// their captured generation at delivery. EntryCheck must be pure
// with respect to external effects; independent instances allow host testing.
class FlightDataSession
{
public:
    enum class State { Live, Replay, LiveWaitingForFreshData, Demo };
    using EntryCheck = bool (*)();
    using Guard = std::function<bool()>;
    explicit FlightDataSession(EntryCheck entryCheck, EntryCheck demoEntryCheck = nullptr);
    ~FlightDataSession();
    static FlightDataSession &instance();

    State state() const { return mState.load(); }
    bool isReplay() const { return state() == State::Replay; }
    bool isDemo() const { return state() == State::Demo; }
    bool allowsFlightSideEffects() const { return state() == State::Live && !mBoundaryRetired.load(); }
    quint64 generation() const { return mGeneration.load(); }
    // Thread-safe revocation ticket for LIVE audio spanning Replay boundaries.
    // This is not a worker/PCM completion acknowledgement or a playback clock.
    quint64 replayIsolationRevision() const { return mReplayIsolationRevision.load(); }
    bool replayRestorationPending() const { return mReplayRestorationPending.load(); }

    // Exactly one authoritative router, on the application thread.
    bool enterReplay(); // bound sessions require coordinator authorization; production disabled
    void leaveReplay(); // returns source ownership to LIVE, keeps effects inhibited
    // Bound sessions require router authorization. Field-level freshness remains
    // provisional until 3B2.2 supplies coherent frames; never confirm just on Stop.
    bool confirmFreshLiveData(quint64 generation);

    void noteRecordingRequested();
    void noteStopRecordingRequested();
    bool recordingRequested() const { return mRecordingRequested.load(); }

private:
    friend class FlightDataRouter;
    friend class DemoService;
    friend class SourceTransitionCoordinator;
    bool enterDemo();
    bool resetDemo();
    bool leaveDemo();
    bool demoBoundary(State next);
    // A plain session is not a QObject. Routers observe this weak lifetime
    // marker instead of dereferencing a session retired by a direct receiver.
    std::shared_ptr<char> mLifetime = std::make_shared<char>();
    FlightDataRouter *mBoundaryOwner = nullptr; // identity only, cleared on retirement
    bool mEverBound = false; // application thread; reattachment is unsupported
    std::atomic<bool> mBoundaryRetired{false};
    void setSourceResetHook(std::function<void(quint64)> hook) { mSourceResetHook = hook; }
    void setBoundaryGuards(Guard transition, Guard fresh) {
        mTransitionGuard = transition; mFreshGuard = fresh;
    }
    Guard mTransitionGuard, mFreshGuard;
    Guard mDemoMenuGuard; // stack-scoped user-entry authorization; absent otherwise
    std::function<void(quint64)> mSourceResetHook;
    EntryCheck mEntryCheck, mDemoEntryCheck;
    std::atomic<State> mState{State::Live};
    std::atomic<quint64> mReplayIsolationRevision{0};
    std::atomic<bool> mReplayRestorationPending{false};
    std::atomic<quint64> mGeneration{0};
    bool mTransitioning = false; // application-thread reentrancy guard
    std::atomic<bool> mRecordingRequested{false};
};

#endif
