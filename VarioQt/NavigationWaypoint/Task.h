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

#ifndef TASK_H
#define TASK_H

#include <QObject>
#include <QTime>
#include <QList>
#include "Turnpoint.h"
#include <QTimer>
#include "Avionics/FlightDataRouter.h"
#include "TaskOptimiser.h"
#include "Avionics/Glider.h"
#include "Avionics/WindManager.h"
#include "NavigationUtils/FaiAssistCompute.h"

class Task : public QObject
{
    Q_OBJECT
public:
    explicit Task(Glider *pGlider, FaiAssistCompute *pFAC, QObject *parent = nullptr);
    ~Task();

    enum TaskType {Race, TimeGates, ElapsedTime};
    enum TaskTurnpointType {Takeoff, SSS, ESS, GOAL, TP};


    TaskType getTaskType() const;
    void setTaskType(const TaskType &value);

    QTime getSSSTime() const;
    void setSSSTime(const QTime &value);
    void setSSSTimeGates(const QList<QTime> &gates);

    QTime getTaskDeadline() const;
    void setTaskDeadline(const QTime &value);

    QList<QTime> timeGates;

    void loatMTKFile(QString filename);
    void saveMTKFile(QString filename);
    void saveMTKFileDefault();

    TurnPoint editedTurnpoint;

    void moveTpUp(int index);
    void moveTpDown(int index);

    int getSSSIndex() const;
    void setSSSIndex(int value);

    int getESSIndex() const;
    void setESSIndex(int value);

    Task::TaskTurnpointType getTurnpointType(int tpid);
    QString getTurnpointTypeStr(int tpid);

    QList<TurnPoint> getTurnPoints() const;
    void setTurnPoints(const QList<TurnPoint> &value);

    void clear();

    void addTurnpoint(TurnPoint tp);
    void saveTurnpoint(TurnPoint tp, int tpId);
    void deleteTurnpoint(int tpId);
    void clearTurnpoints();

    void computeIDs();
    void computeSetIDs();

    bool getFlying() const;

    Coord getCenter() const;
    Coord getNextNavTarget();
    Coord getOptimisedLocation(int id);

    Angle getCourse() const;
    double getCourseToWp();

    double getGoalLineAngle(int tpId);
    int getNavTargetIndex() const;
    void setNavTargetIndex(int value);

    bool zoom();

    float getDistWp(bool getCenter = false);
    float getDistGoal();

    bool tryGetHeightWp(int &outMeters);
    bool tryGetHeightGoal(int &outMeters);
    int getHeightWp();
    int getHeightGoal();

    float getGlideWp();
    float getGlideGoal();

    QTime getNextTimeGate();
    QTime getElapsedTime();
    bool elapsedTimeAvailable() const;
    float getDistFlown();
    float getAverageSpeed();
    bool tryGetAverageSpeed(float &value);

    float getOptimisedTaskLength();

    void navToSpecialWp(Waypoint wp);
    void navToTaskTp(int tpId);
    void navToTaskTp();
    void resetTask();
    void resetSourceState();
    bool centerAvailable() const { return mCenterAvailable; }
    bool courseAvailable() const { return mCourseAvailable; }
    bool startAvailable() const { return mStartAvailable; }
    bool navigationAvailable() const;
    // Geometry for the CURRENT configured task/target, not evidence of the
    // recorded flight's task, takeoff, start or progress. Legacy UI gates remain.
    struct SelectedNavigation {
        bool available = false;
        qint64 sourceTimeMs = -1;
        Coord target;
        double distanceWpKm = 0, distanceGoalKm = 0, bearingRadians = 0;
    };
    bool bindFlightProcessing(FlightDataRouter &router);
    SelectedNavigation selectedNavigation();


    bool getNavToSpecial() const;

    QString getNextWpName();

    double getCourseToWpOptimised();
    double getNextTargetRadius();
    float getSpeedToSSS();
    /* Before take-off the task plot is drawn around the optimised start
       point rather than the instrument's position, so the task can be read
       from where it will be flown. Off shows the real position instead. */
    bool getCenterOnStart() const;
    void setCenterOnStart(bool value);

    /* The optimised start point — the exit/entry point on the SSS cylinder
       the shortest route uses — or, without an optimised route, the centre
       of the SSS (or of the first turnpoint when the task has no SSS). */
    Coord getStartPoint() const;

    int getTaskFileVersion() const;

    TurnPoint getSpecialTurnpoint();
    bool getNavToOptimisedFai() const;
    void setNavToOptimisedFai(bool value);

    bool getOptimumStart() const;
    void setOptimumStart(bool value);

signals:
    void tasktp(int tpIndex);

public:
    /* The task is normally advanced from a 100 ms timer, which is ample when
       the flight arrives in real time. Replayed at speed it is not: the
       aircraft can cross a turnpoint cylinder entirely between two ticks and
       the turnpoint is never registered. Exposed so a replay can drive the
       check from the fixes themselves, where nothing can be stepped over. */
    void checkProgress();

private slots:
    void taskProgressionTimerTick();

public slots:
    void setCourse(Angle value);
    void setCenter(Coord value);
    void doTakeoff();
    void doLand();

private:

#ifdef __armel__
    const QString taskFilename = "/mnt/mipfly/defaultTask.mtk";
#else
    const QString taskFilename = "defaultTask.mtk";
#endif

    TaskType taskType;
    QTime SSSTime;
    QTime taskDeadline;

    QTime taskStartTimeVirtual;     //task start time according to competition rules (Race, TimeGates etc)
    QTime taskStartTime;
    QTime recomputeArrivalHeightTime;

    int SSSIndex = -1;
    int ESSIndex = -1;

    int navTargetIndex = 0;
    bool mNavTargetManuallySelected = false;

    QList<TurnPoint> turnPoints;
    TurnPoint specialTurnpoint;
    bool navToSpecial = false;
    bool optimumStart = false;
    bool mTurnPointNearWarningActive = false;

    bool flying = false;

    QPointer<FlightDataRouter> mProcessingRouter;
    QList<QMetaObject::Connection> mProcessingConnections;
    quint64 mProcessingCommit = 0, mProcessingSegment = 0;
    qint64 mProcessingTime = -1, mPositionTime = -1;
    bool mTypedGeometry = false, mReplayConfigurationLocked = false;
    bool configurationMutable() const;
    bool mCenterAvailable = false, mCourseAvailable = false, mStartAvailable = false;
    bool mPositionSuspended = false; // LIVE position outage; progress is kept
    void suspendPosition();
    Coord center;
    Angle course;

    bool centerOnStart = true;

    void prepareFlight();

    QTimer taskProgressionTimer;

    bool _zoom = false;

    const int taskFileVersion = 100;
    bool loadingFromFile = false; // suppresses mid-load saves triggered by setters

    bool alarm5MinSSSActivated = false;
    bool alarmSSSActivated = false;

    bool navToOptimisedFai = false;

    QTime debateSSSTime(QTime now);

    TaskOptimiser taskOptimiser;

    Glider *mPGlider;
    FaiAssistCompute *mPFAC;

};
QDataStream &operator<<(QDataStream &out, const Task &task);
QDataStream &operator>>(QDataStream &in, Task &task);

#endif // TASK_H
