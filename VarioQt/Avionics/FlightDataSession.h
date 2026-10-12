#ifndef FLIGHTDATASESSION_H
#define FLIGHTDATASESSION_H

#include <QtGlobal>
#include <atomic>
#include <functional>
#include <memory>

class FlightDataRouter;

// Runtime isolation only: no playback, clock, data injection or persistence.
// Mutations, entry checks and generation queries belong to the application
// thread. Mode/effect queries are atomic for audio/airspace workers. EntryCheck must be pure
// with respect to external effects; independent instances allow host testing.
class FlightDataSession
{
public:
    enum class State { Live, Replay, LiveWaitingForFreshData };
    using EntryCheck = bool (*)();
    using Guard = std::function<bool()>;
    explicit FlightDataSession(EntryCheck entryCheck);
    ~FlightDataSession();
    static FlightDataSession &instance();

    State state() const { return mState.load(); }
    bool isReplay() const { return state() == State::Replay; }
    bool allowsFlightSideEffects() const { return state() == State::Live && !mBoundaryRetired.load(); }
    quint64 generation() const { return mGeneration; }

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
    std::function<void(quint64)> mSourceResetHook;
    EntryCheck mEntryCheck;
    std::atomic<State> mState{State::Live};
    quint64 mGeneration = 0;
    bool mTransitioning = false; // application-thread reentrancy guard
    std::atomic<bool> mRecordingRequested{false};
};

#endif
