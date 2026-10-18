#ifndef NAVI_BINDINGS_H
#define NAVI_BINDINGS_H

// Internal runtime seam, not a navigation service or an alternative renderer.
#include "Navi.h"
#include "NavigationUtils/Coord.h"
#include <QObject>
#include <QPointer>
#include <QTimer>
#include <functional>
#include <utility>

class Aircraft;
class LastLift;
class Task;
class FlightDataRouter;
class WindManager;

namespace NaviRuntime {
struct Context {
    quint64 generation = 0;
    bool supported = false, ready = false, publishing = false;
    // Distinguishes scalar/typed/retired authority even within one generation.
    int authority = 0;
};
struct Inputs {
    double trackDegrees = 0;
    bool fix = false, course = false, speedCourse = false;
    Coord position, waypoint, optimized, lift;
    QString optimizedTarget;
    bool optimizedAvailable = false;
    double windFromDegrees = 0, windSpeedMps = 0;
    bool windDirectionAvailable = false, windSpeedAvailable = false;
    bool positionAvailable = false, waypointAvailable = false, liftAvailable = false;
};
struct Reader {
    std::function<Context()> context;
    std::function<Inputs()> inputs;
    std::function<QString()> speedUnit;
    Reader() = default;
    Reader(std::function<Context()> c, std::function<Inputs()> i,
           std::function<QString()> u = {})
        : context(std::move(c)), inputs(std::move(i)), speedUnit(std::move(u)) {}
};
class Controller : public QObject {
public:
    enum Invalid { Track = 1, Position = 2, Waypoint = 4, Lift = 8, Wind = 16, All = 31 };
    static Controller *existing(Navi &navi);
    static Controller *attach(Navi &navi, Reader reader);
    void request();
    void invalidate(int fields = All);
private:
    Controller(Navi &navi, Reader reader);
    bool synchronize(Context &context);
    void collect();
    void refreshPresentation();
    void clear(int fields, quint64 generation);
    QPointer<Navi> mNavi;
    Reader mReader;
    QTimer mPoll;
    Context mContext;
    bool mInitialized = false, mQueued = false;
    quint64 mTicket = 0;
};
// Explicit model injection for isolated real-source tests. No singleton ownership.
struct Sources {
    Aircraft *aircraft;
    Task *task;
    LastLift *lastLift;
    FlightDataRouter *router;
    WindManager *wind;
    Sources(Aircraft *a, Task *t, LastLift *l, FlightDataRouter *r, WindManager *w = nullptr)
        : aircraft(a), task(t), lastLift(l), router(r), wind(w) {}
};
Controller *bind(Navi &navi, const Sources &sources);
}
#endif
