/*
VarioQt
Copyright (C) 2019  SC TechSwarm SRL

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

#ifndef AIRSPACETHREAD_H
#define AIRSPACETHREAD_H
#include <QWidget>
#include "StoppableThread.h"
#include "Avionics/FlightWarningToken.h"
#include "NavigationUtils/Coord.h"
#include "Airspace/AirspaceWarningPolicy.h"
#include <QElapsedTimer>
#include "UnitsUtils/Height.h"
#include <QMutex>
#include <QStringList>
#include <functional>

// One currently-violated airspace, published for the airspace menu to read
// without touching the live parse under the heavy `accessible` lock.
struct AirspaceViolation
{
    QString name;
    QString file;          // source OpenAir file
    QString description;   // e.g. "A  GND -> FL95"

    bool operator==(const AirspaceViolation &other) const {
        return name == other.name && file == other.file && description == other.description;
    }
};

class AirSpaceThread : public StoppableThread
{
    Q_OBJECT
    void process();
public:
    QMutex accessible;
    using MonotonicNow = std::function<qint64()>;
    explicit AirSpaceThread(MonotonicNow now = {});
    ~AirSpaceThread();

    Coord mapCenter;
    Coord drawableAssert;
    int altitudeMeters;
    OpenAirParser *_p = nullptr;

    float getNear() const;
    void setNear(float value);

    float getVeryNear() const;
    void setVeryNear(float value);

    float getVerticalWarningMeters() const;
    void setVerticalWarningMeters(float value);

    float getDrawHLimit() const;
    void setDrawHLimit(float value);

    bool getAirspaceFrontUp() const;
    void setAirspaceFrontUp(bool value);
    void saveSettings();

    // Ignore whole airspace classes (E / F / G). Ignored classes raise no
    // warning and are not drawn. Persisted immediately.
    bool getIgnoreClass(AirSpaceClass c) const;
    void setIgnoreClass(AirSpaceClass c, bool ignore);

    // Ignore one specific airspace entity — e.g. a country-wide class A that
    // would otherwise report a permanent violation. Keyed by (file, name), since
    // names are not unique across files.
    void ignoreAirspace(const QString &file, const QString &name);
    void unignoreAirspace(const QString &file, const QString &name);
    bool isIgnored(const QString &file, const QString &name) const;
    QList<AirspaceViolation> ignoredAirspaces() const;
    void clearIgnoredAirspaces();

    // Every airspace entity in the active files (name + description), for the
    // airspace menu's "All airspaces" list.
    QList<AirspaceViolation> allAirspaces();

    // Snapshot of the airspaces currently in violation, for the airspace menu.
    struct Evaluation {
        enum class State { Unavailable, Clear, Conflict };
        State state = State::Unavailable;
        QList<AirspaceViolation> violations;
    };
    Evaluation evaluation() const;
    QList<AirspaceViolation> violatedAirspaces();
    bool silentOnGround() const;
    void setSilentOnGround(bool enabled);
    void groundCandidateRevoked();
    void groundInputsLost();
    void flightConfirmed();
    void automaticGroundConfirmed(bool qualified);
    void initializeGroundEligibility(bool initialBoot);
    void bindNavigation(FlightDataRouter &router, class NmeaParser &parser);
    void barometricLinkLost();

    void reset();
    struct Quiescence {
        quint64 request=0, generation=0;
        bool held=false, complete=false;
    };
    bool requestQuiescence(quint64 request);
    Quiescence quiescence() const;
    bool releaseQuiescence(quint64 request);

signals:
    void evaluationChanged();

protected:
    void run() Q_DECL_OVERRIDE;
private:
    struct NavigationInput {
        FlightWarningToken source;
        Coord position;
        int altitudeMeters = 0;
        bool positionAvailable = false;
        bool altitudeAvailable = false;
        QDeadlineTimer positionDeadline;
    };
    void acceptPosition(FlightWarningToken source, const Coord *position, QDeadlineTimer deadline);
    void acceptAltitude(FlightWarningToken source, Height altitude);
    void retirePosition();
    void resetNavigation();
    void prepareInput(FlightWarningToken source); // mInputMutex held
    void retireExpiredPosition();                 // mInputMutex held
    void retireEvaluation();                      // mInputMutex held
    void refreshInputValidity();                  // mInputMutex held
    void calculate(const NavigationInput &input, FlightWarningToken producer);
    void publishEvaluation(const NavigationInput &input, FlightWarningToken producer,
                           AirspaceWarningPolicy::Conflicts conflicts, QList<AirspaceViolation> violations);
    bool mSilentOnGround = false;
    bool mGroundPending = false;
    bool mGroundEstablished = false;
    bool mTakeoffRearm = false;
    quint64 mGroundGeneration = 0;
    mutable QMutex mInputMutex;
    NavigationInput mInput;
    std::shared_ptr<FlightWarningToken::InputValidity> mInputValidity;
    Evaluation mEvaluation;
    FlightWarningToken mEvaluationProducer;
    mutable QMutex mWorkMutex;
    Quiescence mQuiescence;
    bool mWorkInFlight=false;
    QPainterPath pathNear;
    QPainterPath pathVeryNear;
    QPainterPath pathDrawDistance;

    bool airspaceFrontUp;

    float drawHLimit = 5000;
    float near;
    float veryNear;
    int   drawDistance = 100000;
    float verticalWarningMeters;

    // Policy and parser share the accessible mutex for evaluation and reload.
    AirspaceWarningPolicy mWarningPolicy;
    QElapsedTimer mWarningClock;
    MonotonicNow mWarningNow;

    // Ignore settings are guarded by their own
    // light mutex so the menu (main thread) never blocks on the ~10 s `process()`
    // holding `accessible`.
    mutable QMutex mIgnoreMutex;
    bool        mIgnoreClassE = false;
    bool        mIgnoreClassF = false;
    bool        mIgnoreClassG = false;
    /* Transponder and radio mandatory zones are an equipment requirement rather
       than airspace one may not enter, and they are published from the ground
       up even where the controlled airspace above them starts thousands of feet
       higher -- so left alone they warn continuously. */
    bool        mIgnoreTmz    = false;
    // Ignored entities, each encoded as "file\x1fname" (see igKey()).
    QStringList mIgnoredKeys;
    // Set whenever the ignore settings change, to force a full drawable
    // re-evaluation on the next cycle so restored airspaces reappear.
    bool        mForceDrawAssert = false;

    bool isIgnored(const AirSpace &as) const;

    AirSpaceDistanceType assessConflicts(int idx, const QPainterPath &local, bool evaluate);
};

#endif // AIRSPACETHREAD_H
