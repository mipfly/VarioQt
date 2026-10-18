#include "NaviBindings.h"
#include <QThread>
#include <cmath>
#include <utility>

namespace NaviRuntime {
namespace {
const char bindingName[] = "navi-b1-runtime-bindings";
bool valid(const Coord &c)
{
    return c.isValid() && std::isfinite(c.getLat().toDouble())
        && std::isfinite(c.getLon().toDouble())
        && std::abs(c.getLat().toDouble()) <= 90
        && std::abs(c.getLon().toDouble()) <= 180;
}
bool bearing(const Coord &from, const Coord &to, double &degrees)
{
    if (!valid(from) || !valid(to)) return false;
    if (from.getLat().toDouble() == to.getLat().toDouble()
        && from.getLon().toDouble() == to.getLon().toDouble()) return false;
    const double radians = from.bearingTo(to);
    degrees = radians * (180. / M_PI);
    return std::isfinite(degrees);
}
bool sameEpoch(const Context &a, const Context &b)
{
    return a.generation == b.generation && a.authority == b.authority
        && a.supported == b.supported && a.ready == b.ready;
}
}
Controller *Controller::existing(Navi &navi)
{
    return dynamic_cast<Controller *>(navi.findChild<QObject *>(bindingName, Qt::FindDirectChildrenOnly));
}
Controller *Controller::attach(Navi &navi, Reader reader)
{
    Q_ASSERT(navi.thread() == QThread::currentThread());
    if (auto *bound = existing(navi)) return bound;
    return new Controller(navi, std::move(reader));
}
Controller::Controller(Navi &navi, Reader reader)
    : QObject(&navi), mNavi(&navi), mReader(std::move(reader)), mPoll(this)
{
    setObjectName(bindingName);
    connect(&mPoll, &QTimer::timeout, this, [this] { refreshPresentation(); request(); });
    mPoll.start(100);
    refreshPresentation();
    collect(); // Accept already-qualified model state; no invented sample age.
}
void Controller::refreshPresentation()
{
    if (!mNavi || !mReader.speedUnit) return;
    const QString unit=mReader.speedUnit();
    const bool known=unit=="kmh" || unit=="kts" || unit=="mph";
    mNavi->setWindSpeedUnit(unit=="kts" ? Navi::WindSpeedUnit::Knots
        : unit=="mph" ? Navi::WindSpeedUnit::Mph : Navi::WindSpeedUnit::Kmh, !known);
}
void Controller::clear(int fields, quint64 generation)
{
    ++mTicket; mQueued = false;
    if (!mNavi) return;
    auto s = mNavi->snapshot();
    if (fields == All) s = Navi::Snapshot();
    if (fields & Track) { s.trackValid = false; s.track = 0; }
    if (fields & (Position | Waypoint)) { s.rawWaypointValid = false; s.rawWaypoint = 0; }
    if (fields & (Position | Lift)) { s.lastLiftValid = false; s.lastLift = 0; }
    if (fields & (Track | Position | Waypoint | Lift)) {
        s.optimizedWaypointValid = false; s.optimizedWaypoint = 0; s.optimizedTarget.clear();
    }
    if (fields & Wind) {
        s.windFromValid = s.windSpeedValid = false;
        s.windFrom = s.windSpeedMps = 0;
    }
    s.sourceGeneration = generation;
    mNavi->setSnapshot(s);
}
bool Controller::synchronize(Context &context)
{
    context = mReader.context();
    if (!mInitialized || !sameEpoch(context, mContext)) {
        clear(All, context.generation);
        mContext = context; mInitialized = true;
    }
    if (!context.supported || !context.ready) {
        clear(All, context.generation);
        return false;
    }
    return true;
}
void Controller::request()
{
    Context context;
    if (!synchronize(context) || context.publishing || mQueued) return;
    mQueued = true;
    const quint64 ticket = ++mTicket;
    QTimer::singleShot(0, this, [this, ticket] {
        if (!mQueued || ticket != mTicket) return;
        mQueued = false; collect();
    });
}
void Controller::invalidate(int fields)
{
    Context context;
    synchronize(context);
    clear(fields, context.generation);
    request();
}
void Controller::collect()
{
    Context before;
    if (!mNavi || !synchronize(before) || before.publishing) return;
    const quint64 ticket = mTicket;
    const auto in = mReader.inputs();
    const auto after = mReader.context();
    if (!sameEpoch(before, after) || after.publishing || ticket != mTicket) {
        Context current; synchronize(current);
        if (!after.publishing) request();
        return;
    }
    Navi::Snapshot s;
    s.sourceGeneration = before.generation;
    s.trackValid = in.fix && in.course && in.speedCourse && std::isfinite(in.trackDegrees);
    if (s.trackValid) s.track = in.trackDegrees;
    if (in.positionAvailable && valid(in.position)) {
        s.rawWaypointValid = in.waypointAvailable && bearing(in.position, in.waypoint, s.rawWaypoint);
        s.optimizedWaypointValid = s.rawWaypointValid && in.optimizedAvailable
            && !in.optimizedTarget.isEmpty() && bearing(in.position, in.optimized, s.optimizedWaypoint);
        if (s.optimizedWaypointValid) s.optimizedTarget = in.optimizedTarget;
        s.lastLiftValid = in.liftAvailable && bearing(in.position, in.lift, s.lastLift);
    }
    s.windSpeedValid = in.windSpeedAvailable && std::isfinite(in.windSpeedMps) && in.windSpeedMps >= 0;
    if (s.windSpeedValid) s.windSpeedMps = in.windSpeedMps;
    // Calm has a real magnitude but no direction; no positive-speed deadband.
    s.windFromValid = s.windSpeedValid && s.windSpeedMps > 0
        && in.windDirectionAvailable && std::isfinite(in.windFromDegrees);
    if (s.windFromValid) {
        s.windFrom = std::fmod(in.windFromDegrees, 360.);
        if (s.windFrom < 0) s.windFrom += 360.;
    }
    // Invalid scalar storage is deterministic and never a sentinel direction.
    if (!s.rawWaypointValid) s.rawWaypoint = 0;
    if (!s.lastLiftValid) s.lastLift = 0;
    if (!s.optimizedWaypointValid) s.optimizedWaypoint = 0;
    mNavi->setSnapshot(s);
}
}
