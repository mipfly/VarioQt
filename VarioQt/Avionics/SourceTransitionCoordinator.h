#ifndef SOURCETRANSITIONCOORDINATOR_H
#define SOURCETRANSITIONCOORDINATOR_H
#include "FlightDataRouter.h"

// Application-thread sequencer only. No reader, scheduling or sample API.
class SourceTransitionCoordinator : public QObject {
public:
    explicit SourceTransitionCoordinator(FlightDataRouter &router, QObject *parent = nullptr);
    ~SourceTransitionCoordinator();
    static SourceTransitionCoordinator &instance();
    // true means executed successfully OR accepted for deferred execution.
    // Conflicting/nested requests fail; no nested event-loop execution.
    bool requestBeginReplay();
    bool requestEndReplay();
    bool requestBeginDemo();
    bool requestResetDemo(); // loop/seek: full ACK barrier, never an in-place epoch swap
    bool requestEndDemo();
private:
    enum class Request { None, Begin, End, BeginDemo, ResetDemo, EndDemo };
    bool request(Request request);
    void schedule();
    bool execute(Request request);
    QPointer<FlightDataRouter> mRouter;
    Request mPending = Request::None;
    bool mBusy = false, mScheduled = false, mOwnsBoundary = false;
};
#endif
