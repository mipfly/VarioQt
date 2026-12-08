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

#include "Task.h"

#include <QDataStream>
#include <QDebug>
#include <QTime>
#include <cmath>
#include <limits>

#include "Ui/Warning.h"
#include "NavigationUtils/E6b.h"
#include "TaskManager.h"
#include "Avionics/WindManager.h"
#include "Avionics/VarioAverageManager.h"
#ifdef VARIOQT_DESKTOP
#include "Desktop/DesktopSimClock.h"
#endif

static QTime simCurrentLocalTime()
{
#ifdef VARIOQT_DESKTOP
    if (DesktopSimClock::instance().isActive())
        return DesktopSimClock::instance().currentLocalTime();
#endif
    return QTime::currentTime();
}
#include "NavigationUtils/ElevationManager.h"
#include "Avionics/AircraftManager.h"
#include "Avionics/FlightDataSession.h"

namespace {
bool taskFlightOutputsAllowed()
{
    return !FlightDataSession::instance().isReplay()
        && AircraftManager::instance().aircraft.legacyFlightOutputsAllowed();
}
}

Task::Task(Glider *pGlider, FaiAssistCompute *pFAC, QObject *parent) : QObject(parent)
{
    taskType = TaskType::Race;
    SSSTime.setHMS(12,0,0);
    taskDeadline.setHMS(17,0,0);

    mPGlider = pGlider;
    mPFAC = pFAC;

    loatMTKFile(taskFilename);

    taskProgressionTimer.setInterval(100);
    connect(&taskProgressionTimer,SIGNAL(timeout()),this, SLOT(taskProgressionTimerTick()));
    taskProgressionTimer.start();

    if(SSSIndex < 0)computeIDs();
    prepareFlight();
    //SSSIndex = -1;
    recomputeArrivalHeightTime=QTime::currentTime();
}

Task::~Task()
{
    saveMTKFile(taskFilename);
}

Task::TaskType Task::getTaskType() const
{
    return taskType;
}

void Task::setTaskType(const TaskType &value)
{
    if (!loadingFromFile && !configurationMutable()) return;
    taskType = value;
    saveMTKFile(taskFilename);
    prepareFlight();
}

QTime Task::getSSSTime() const
{
    return SSSTime;
}

void Task::setSSSTime(const QTime &value)
{
    if (!loadingFromFile && !configurationMutable()) return;
    SSSTime = value;
    saveMTKFile(taskFilename);
    prepareFlight();
}

QTime Task::getTaskDeadline() const
{
    return taskDeadline;
}

void Task::setTaskDeadline(const QTime &value)
{
    if (!loadingFromFile && !configurationMutable()) return;
    taskDeadline = value;
    saveMTKFile(taskFilename);
    prepareFlight();
}

void Task::loatMTKFile(QString filename)
{
    if (!configurationMutable()) return;
    QFile file(filename);
    if(!file.open(QIODevice::ReadOnly))
        return;

    loadingFromFile = true;
    QDataStream in(&file);
    in>>*this;
    loadingFromFile = false;
}

void Task::saveMTKFile(QString filename)
{
    if(loadingFromFile || !configurationMutable())
        return;

    QFile file(filename);
    if(!file.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return;

    QDataStream out(&file);
    out<<*this;
}

void Task::saveMTKFileDefault()
{
    saveMTKFile(taskFilename);
}

void Task::moveTpUp(int index)
{
    if (!loadingFromFile && !configurationMutable()) return;
    if(index>0)
    {
        TurnPoint tp = turnPoints.at(index);
        turnPoints[index]=turnPoints.at(index-1);
        turnPoints[index-1]=tp;
    }
}

void Task::moveTpDown(int index)
{
    if (!loadingFromFile && !configurationMutable()) return;
    if(index<turnPoints.count()-1)
    {
        TurnPoint tp = turnPoints.at(index);
        turnPoints[index]=turnPoints.at(index+1);
        turnPoints[index+1]=tp;
    }
}

int Task::getSSSIndex() const
{
    return SSSIndex;
}

void Task::setSSSIndex(int value)
{
    if (!loadingFromFile && !configurationMutable()) return;
    SSSIndex = value;
    if(turnPoints.count()>=4)computeSetIDs();
    saveMTKFile(taskFilename);
    prepareFlight();
}

int Task::getESSIndex() const
{
    return ESSIndex;
}

void Task::setESSIndex(int value)
{
    if (!loadingFromFile && !configurationMutable()) return;
    ESSIndex = value;
    if(turnPoints.count()>=4)computeSetIDs();
    saveMTKFile(taskFilename);
    prepareFlight();
}

Task::TaskTurnpointType Task::getTurnpointType(int tpid)
{
    if(tpid == SSSIndex)return TaskTurnpointType::SSS;
    if(tpid == ESSIndex)return TaskTurnpointType::ESS;
    if(tpid == 0)return TaskTurnpointType::Takeoff;
    if(tpid == turnPoints.count()-1)return TaskTurnpointType::GOAL;
    return TaskTurnpointType::TP;
}

QString Task::getTurnpointTypeStr(int tpid)
{
    TaskTurnpointType tpt;
    tpt = getTurnpointType(tpid);
    switch (tpt) {
    case TaskTurnpointType::GOAL:
        return QString("GOAL");
        break;
    case TaskTurnpointType::SSS:
        return QString("SSS");
        break;
    case TaskTurnpointType::ESS:
        return QString("ESS");
        break;
    case TaskTurnpointType::TP:
        return QString("TP");
        break;
    case TaskTurnpointType::Takeoff:
        return QString("TO");
        break;
    default:
        return QString("");
        break;
    }
}

QList<TurnPoint> Task::getTurnPoints() const
{
    return turnPoints;
}

void Task::setTurnPoints(const QList<TurnPoint> &value)
{
    if (!loadingFromFile && !configurationMutable()) return;
    turnPoints = value;
    saveMTKFile(taskFilename);
    prepareFlight();
}

void Task::setSSSTimeGates(const QList<QTime> &gates)
{
    if (!loadingFromFile && !configurationMutable()) return;
    timeGates = gates;
}

void Task::clear()
{
    if (!loadingFromFile && !configurationMutable()) return;
    timeGates.clear();
    turnPoints.clear();
    if(turnPoints.count()>=4)computeIDs();
    saveMTKFile(taskFilename);
    prepareFlight();
}

void Task::addTurnpoint(TurnPoint tp)
{
    if (!loadingFromFile && !configurationMutable()) return;
    turnPoints.append(tp);
    if(turnPoints.count()>=4)computeIDs();
    saveMTKFile(taskFilename);
    prepareFlight();
}

void Task::saveTurnpoint(TurnPoint tp, int tpId)
{
    if (!loadingFromFile && !configurationMutable()) return;
    if(tpId<turnPoints.count())
    {
        turnPoints[tpId]=tp;
    }
    saveMTKFile(taskFilename);
    prepareFlight();
}

void Task::deleteTurnpoint(int tpId)
{
    if (!loadingFromFile && !configurationMutable()) return;
    if(tpId<turnPoints.count())
    {
        turnPoints.removeAt(tpId);
    }
    if(turnPoints.count()>=4)computeIDs();
    saveMTKFile(taskFilename);
    prepareFlight();
}

void Task::clearTurnpoints()
{
    if (!loadingFromFile && !configurationMutable()) return;
    turnPoints.clear();
    computeIDs();
    saveMTKFile(taskFilename);
    prepareFlight();
}

void Task::computeIDs()
{
    if (!loadingFromFile && !configurationMutable()) return;
    if(turnPoints.count()==0)
    {
        SSSIndex = -1;
        ESSIndex = -1;
        return;
    }
    if(turnPoints.count()==1)
    {
        SSSIndex = 0;
        ESSIndex = -1;
        return;
    }
    if(turnPoints.count()==2)
    {
        SSSIndex=0;
        ESSIndex=1;
        return;
    }
    if(turnPoints.count()==3)
    {
        SSSIndex=0;
        ESSIndex=1;
        return;
    }
    if(turnPoints.count()>=4)
    {
        if(SSSIndex <= 0)SSSIndex = 1;
        ESSIndex = turnPoints.count()-2;
        if(SSSIndex>=ESSIndex)SSSIndex = ESSIndex-1;
        return;
    }
    return;
}

void Task::computeSetIDs()
{
    if (!loadingFromFile && !configurationMutable()) return;
    if(ESSIndex<0 || SSSIndex<0)return;
    if(SSSIndex>=ESSIndex)SSSIndex = ESSIndex-1;
}

bool Task::getFlying() const
{
    return flying;
}

Coord Task::getCenter() const
{
    return center;
}

Coord Task::getNextNavTarget()
{
    if(navToSpecial)
    {
        return getSpecialTurnpoint().getWaypoint().coordonate();
    }
    else
    {
        return (taskOptimiser.getTargetCoord(center,navTargetIndex));
    }
}

Coord Task::getOptimisedLocation(int id)
{
    return taskOptimiser.getOptimisedLocation(id);
}

double Task::getNextTargetRadius()
{
    if(navTargetIndex < turnPoints.count())
    return turnPoints.at(navTargetIndex).getRadiusLengthMeters();
    return 0;
}

void Task::setCenter(Coord value)
{
    mPositionTime = -1;
    if (mProcessingRouter && mProcessingRouter->publicationActive()
            && AircraftManager::instance().aircraft.legacyFlightOutputsAllowed()
            && mProcessingRouter->available(FlightDataRouter::Field::Coordinate))
        mPositionTime = mProcessingRouter->nowMs();
    center = value;
    mCenterAvailable = value.isValid();
    if (mCenterAvailable) mPositionSuspended = false;
}

void Task::doTakeoff()
{
    if (!configurationMutable()) return;
    prepareFlight();
    //check if there is a task defined and if there is one set navtospecial to false
    if(turnPoints.count()>0)navToSpecial = false;
    flying = true;
}

void Task::doLand()
{
    if (!configurationMutable()) return;
    flying = false;
}

bool Task::getOptimumStart() const
{
    return optimumStart;
}

void Task::setOptimumStart(bool value)
{
    optimumStart = value;
    taskOptimiser.setOptimumStart(value);
}

bool Task::getCenterOnStart() const
{
    return centerOnStart;
}

void Task::setCenterOnStart(bool value)
{
    centerOnStart = value;
}

Coord Task::getStartPoint() const
{
    if (turnPoints.isEmpty())
        return Coord();

    const int start = qBound(0, SSSIndex, turnPoints.count() - 1);
    Coord point = taskOptimiser.getOptimisedLocation(start);
    if (point.isValid())
        return point;
    return turnPoints.at(start).getWaypoint().coordonate();
}

bool Task::getNavToSpecial() const
{
    return navToSpecial;
}

int Task::getNavTargetIndex() const
{
    return navTargetIndex;
}

void Task::setNavTargetIndex(int value)
{
    navTargetIndex = value;
    mNavTargetManuallySelected = true;
}

bool Task::zoom()
{
    return _zoom;
}

float Task::getDistWp(bool getCenter)
{
    if(navToSpecial)
    {
        return center.distanceSphere(getSpecialTurnpoint().getWaypoint().coordonate()).toKiloMeters();
    }
    else
    {
        if(getCenter)
        {
            if(navTargetIndex < turnPoints.count()-1)
                return center.distanceAuto(turnPoints.at(navTargetIndex).getWaypoint().coordonate()).toKiloMeters();
        }
        return taskOptimiser.getDistanceTarget(center,navTargetIndex);
    }
}

float Task::getSpeedToSSS()
{
    if (!taskFlightOutputsAllowed()) return 0;
    if(navTargetIndex!=SSSIndex)return 0;
    QTime now = simCurrentLocalTime();
    if(now >= SSSTime)return 0;
    float h = now.secsTo(SSSTime);
    if(h<10)return 0;
    h = h/3600;
    float distKm = getDistWp();

    return distKm/h;
}

float Task::getDistGoal()
{
    if(turnPoints.count()>=1)
        return taskOptimiser.getDistanceGoal(center,turnPoints.count()-1);
    else return 0;
}

namespace {
constexpr float kMaxValidNavDistanceKm = 1000.0f;

bool computeArrivalHeightMeters(double gpsMeters, float totalAirDistanceKm,
                                float trimSpeedMps, float averageDaySinkMps,
                                double wpMslHeight, int &outMeters)
{
    if (!std::isfinite(gpsMeters) || !std::isfinite(totalAirDistanceKm) || totalAirDistanceKm < 0.0f
            || !std::isfinite(trimSpeedMps) || trimSpeedMps <= 0.0f
            || !std::isfinite(averageDaySinkMps) || averageDaySinkMps <= 0.0f
            || !std::isfinite(wpMslHeight)) {
        return false;
    }

    const double glide = double(trimSpeedMps) / double(averageDaySinkMps);
    if (!std::isfinite(glide) || glide <= 0.0) return false;

    const double rawHeight = gpsMeters - (double(totalAirDistanceKm) / glide) * 1000.0;
    if (!std::isfinite(rawHeight)
            || rawHeight < double(std::numeric_limits<int>::min())
            || rawHeight > double(std::numeric_limits<int>::max())) {
        return false;
    }

    const double finalHeight = double(static_cast<int>(rawHeight)) - wpMslHeight;
    if (!std::isfinite(finalHeight)
            || finalHeight < double(std::numeric_limits<int>::min())
            || finalHeight > double(std::numeric_limits<int>::max())) {
        return false;
    }

    outMeters = static_cast<int>(finalHeight);
    return true;
}
} // namespace

bool Task::tryGetHeightWp(int &outMeters)
{
    if (!navigationAvailable()
            || !AircraftManager::instance().aircraft.available(FlightDataRouter::Field::GpsAltitude)
            || !mPGlider) {
        return false;
    }

    const float distKm = getDistWp();
    if (!std::isfinite(distKm) || distKm < 0.0f || distKm > kMaxValidNavDistanceKm) {
        return false;
    }

    const float trimMps = float(mPGlider->getTrimSpeed());
    const int trimKmh = mPGlider->getTrimSpeed() * 3.6;
    if (trimMps <= 0.0f || trimKmh <= 0) return false;

    float averageDaySink = 2.0f;
    if (VarioAverageManager::instance().averageSink().value() <= -0.5f)
        averageDaySink = fabsf(VarioAverageManager::instance().averageSink().value());

    const double gpsMeters = AircraftManager::instance().aircraft.gpsHeight().toMeters();

    if (navToSpecial) {
        const Coord specialCoord = getSpecialTurnpoint().getWaypoint().coordonate();
        float totalAirDistance = 0.0f;
        if (!taskOptimiser.tryGetHeightCost(center,
                                            specialCoord,
                                            WindManager::instance().windSpeed().toKilometersPerHour(),
                                            WindManager::instance().windDir().toDegrees(),
                                            trimKmh,
                                            totalAirDistance)) {
            return false;
        }
        const double wpMslHeight = getSpecialTurnpoint().getWaypoint().height();
        return computeArrivalHeightMeters(gpsMeters, totalAirDistance, trimMps, averageDaySink, wpMslHeight, outMeters);
    }

    if (navTargetIndex < 0 || turnPoints.count() <= navTargetIndex) return false;

    float totalAirDistance = 0.0f;
    if (!taskOptimiser.tryGetHeightCost(center,
                                        navTargetIndex,
                                        WindManager::instance().windSpeed().toKilometersPerHour(),
                                        WindManager::instance().windDir().toDegrees(),
                                        trimKmh,
                                        navTargetIndex,
                                        totalAirDistance)) {
        return false;
    }

    double wpMslHeight = 0.0;
    int targetElevation = ElevationManager::instance().elevation.getElevation(getNextNavTarget());
    if (targetElevation > 0)
        wpMslHeight = targetElevation;
    else
        wpMslHeight = turnPoints.at(getNavTargetIndex()).getWaypoint().height();

    return computeArrivalHeightMeters(gpsMeters, totalAirDistance, trimMps, averageDaySink, wpMslHeight, outMeters);
}

int Task::getHeightWp()
{
    int meters = 0;
    if (!tryGetHeightWp(meters)) return 10000;
    return meters;
}

bool Task::tryGetHeightGoal(int &outMeters)
{
    if (!navigationAvailable()
            || !AircraftManager::instance().aircraft.available(FlightDataRouter::Field::GpsAltitude)
            || !mPGlider
            || turnPoints.count() <= 1
            || navTargetIndex < 0 || navTargetIndex >= turnPoints.count()) {
        return false;
    }

    const float distKm = getDistGoal();
    if (!std::isfinite(distKm) || distKm < 0.0f || distKm > kMaxValidNavDistanceKm) {
        return false;
    }

    const float trimMps = float(mPGlider->getTrimSpeed());
    const int trimKmh = mPGlider->getTrimSpeed() * 3.6;
    if (trimMps <= 0.0f || trimKmh <= 0) return false;

    float averageDaySink = 2.0f;
    if (VarioAverageManager::instance().averageSink().value() <= -0.5f)
        averageDaySink = fabsf(VarioAverageManager::instance().averageSink().value());

    float totalAirDistance = 0.0f;
    if (!taskOptimiser.tryGetHeightCost(center,
                                        navTargetIndex,
                                        WindManager::instance().windSpeed().toKilometersPerHour(),
                                        WindManager::instance().windDir().toDegrees(),
                                        trimKmh,
                                        turnPoints.count() - 1,
                                        totalAirDistance)) {
        return false;
    }

    const double gpsMeters = AircraftManager::instance().aircraft.gpsHeight().toMeters();
    const double wpMslHeight = turnPoints.last().getWaypoint().height();
    return computeArrivalHeightMeters(gpsMeters, totalAirDistance, trimMps, averageDaySink, wpMslHeight, outMeters);
}

int Task::getHeightGoal()
{
    int meters = 0;
    if (!tryGetHeightGoal(meters)) return 10000;
    return meters;
}

float Task::getGlideWp()
{

    if(navToSpecial)
    {
        int hDiff = AircraftManager::instance().aircraft.gpsHeight().toMeters() - getSpecialTurnpoint().getWaypoint().height();

        if(hDiff == 0)return 0;

        float disntace = getDistWp();

        disntace *= 1000;

        return disntace / hDiff;
    }
    else
    {
        if(navTargetIndex < 0 || navTargetIndex >= turnPoints.count())return 0;
        int hDiff = AircraftManager::instance().aircraft.gpsHeight().toMeters() - turnPoints.at(navTargetIndex).getWaypoint().height();

        if(hDiff == 0)return 0;

        float disntace = getDistWp();

        disntace *= 1000;

        return disntace / hDiff;
    }

}

float Task::getGlideGoal()
{
    if(turnPoints.count() == 0)return 0;
    int hDiff = AircraftManager::instance().aircraft.gpsHeight().toMeters() - turnPoints.last().getWaypoint().height();
    if(hDiff == 0)return 0;

    float disntace = getDistGoal();

    disntace *= 1000;

    return disntace / hDiff;
}

QTime Task::getNextTimeGate()
{
    if (!taskFlightOutputsAllowed()) return QTime();
    QTime now = simCurrentLocalTime();
    if(now < SSSTime)return SSSTime;

    for(int i=0;i<timeGates.count();i++)
    {
        if(now < timeGates[i])return timeGates[i];
    }
    return QTime(0,0,0,0);
}

bool Task::elapsedTimeAvailable() const
{
    if (!taskFlightOutputsAllowed()) return false;
    if (turnPoints.isEmpty() || !SSSTime.isValid()) return false;
    if (simCurrentLocalTime() < SSSTime || navTargetIndex == SSSIndex) return true;
    return mStartAvailable && taskStartTime.isValid() && taskStartTimeVirtual.isValid();
}

bool Task::navigationAvailable() const
{
    if (!taskFlightOutputsAllowed() || !mCenterAvailable) return false;
    if (navToSpecial) return navToOptimisedFai ? mPFAC->targetAvailable()
        : specialTurnpoint.getWaypoint().coordonate().isValid();
    return navTargetIndex >= 0 && navTargetIndex < turnPoints.count();
}

QTime Task::getElapsedTime()
{
    if (!elapsedTimeAvailable()) return QTime();
    QTime now = simCurrentLocalTime();
    if(now<SSSTime)
    {
        QTime retTime = QTime(0,0);
        retTime = retTime.addSecs(-1 * SSSTime.secsTo(now));
        return retTime;
    }

    if(navTargetIndex == SSSIndex)
    {
        //we didn't cross the start line yet
        QTime retTime = QTime(0,0);
        retTime = retTime.addSecs(SSSTime.secsTo(now));
        return retTime;
    }

    QTime retTime = QTime(0,0);
    retTime = retTime.addSecs(taskStartTimeVirtual.secsTo(now));
    return retTime;
}

float Task::getDistFlown()
{
    return taskOptimiser.getOptimisedTaskLength() - taskOptimiser.getDistanceGoal(center,navTargetIndex);
}

float Task::getAverageSpeed()
{
    float value = 0;
    tryGetAverageSpeed(value);
    return value;
}

bool Task::tryGetAverageSpeed(float &value)
{
    value = 0;
    if (!mStartAvailable || !taskStartTime.isValid() || !taskStartTimeVirtual.isValid()
            || !mCenterAvailable || turnPoints.count() < 2
            || navTargetIndex < 0 || navTargetIndex >= turnPoints.count()) return false;
    const QTime elapsed = getElapsedTime();
    if (!elapsed.isValid()) return false;
    const float seconds = QTime(0,0,0).secsTo(elapsed);
    if (!std::isfinite(seconds) || seconds <= 0) return false;
    const float length = taskOptimiser.getOptimisedTaskLength();
    if (!std::isfinite(length) || length < 0) return false;
    const float distance = getDistFlown();
    if (!std::isfinite(distance) || distance < 0) return false;
    const float average = distance / (seconds / 3600);
    if (!std::isfinite(average)) return false;
    value = average;
    return true;
}

float Task::getOptimisedTaskLength()
{
    return taskOptimiser.getOptimisedTaskLength();
}

TurnPoint Task::getSpecialTurnpoint()
{
    if(navToOptimisedFai == true)
    {
        return mPFAC->getTargetTp();
    }
    else
    {
        return specialTurnpoint;
    }
}

void Task::navToSpecialWp(Waypoint wp)
{
    specialTurnpoint.setWaypoint(wp);
    specialTurnpoint.setGoal(TurnPoint::GoalType::CylinterEnter);
    specialTurnpoint.setRadiusLengthMeters(100);
    navToSpecial = true;
    navToOptimisedFai = false;
}

QString Task::getNextWpName() {

    if (navToSpecial) {
        return getSpecialTurnpoint().getWaypoint().name();
    } else {
        if(navTargetIndex>=turnPoints.count())return QString("-");
        return turnPoints.at(navTargetIndex).getWaypoint().name();
    }
}

void Task::navToTaskTp(int tpId)
{
    setNavTargetIndex(tpId);
    navToSpecial = false;
}

void Task::navToTaskTp()
{
    navToSpecial = false;
}

void Task::resetTask()
{
    navToSpecial = false;
    alarm5MinSSSActivated = false;
    alarmSSSActivated = false;
    prepareFlight();
}



void Task::taskProgressionTimerTick()
{
    checkProgress();
}

void Task::checkProgress()
{
    if (!taskFlightOutputsAllowed()) return;
    bool SSSZoom = false;
    if(flying == false)return;
    if(turnPoints.count()<2)return;
    if(navTargetIndex>=turnPoints.count())return;

    if(!mPositionSuspended && getDistWp() < 250)
    {
        //we are attempting to get to the wp
        mTurnPointNearWarningActive = true;
    }

    if(mTurnPointNearWarningActive && getDistWp() > 300)
    {
        mTurnPointNearWarningActive = false;
        Warning::showWarningSound(tr("TASK INFO"),tr("TP missed"),5,"turnpointMissed.wav");
    }

    if(!mPositionSuspended && recomputeArrivalHeightTime.secsTo(simCurrentLocalTime())>10)
    {
        getHeightGoal();
        recomputeArrivalHeightTime = simCurrentLocalTime();
    }

    if(!alarm5MinSSSActivated)
    {
        QTime now = simCurrentLocalTime();
        if(now.secsTo(SSSTime)<60*5)
        {
            alarm5MinSSSActivated = true;
            Warning::showWarningSound(tr("TASK INFO"),tr("5 min to SSS"),5,"fiveMinToStart.wav");
        }
    }

    if(!alarmSSSActivated)
    {
        QTime now = simCurrentLocalTime();
        if(now.secsTo(SSSTime)<0)
        {
            alarmSSSActivated = true;
            emit tasktp(navTargetIndex);
            Warning::showWarningSound(tr("TASK INFO"),tr("Start open"),5,"taskOpen.wav");
        }
    }

    if(mPositionSuspended)return; // time alarms above still run
    if(navTargetIndex == SSSIndex || navTargetIndex == SSSIndex+1)
    {
        //we are still at or arround start

        bool SSSGoalReached = turnPoints[SSSIndex].goalReached(center);
        SSSZoom = turnPoints[SSSIndex].isClose();
        if(SSSIndex<turnPoints.count() && SSSGoalReached)
        {
            QTime now = simCurrentLocalTime();

            if(now>SSSTime)
            {
                if(navTargetIndex == SSSIndex)
                {
                    //task is started for the first time
                    emit tasktp(navTargetIndex);
                    navTargetIndex ++;
                    mNavTargetManuallySelected = false;
                    Warning::showWarningSound(tr("TASK INFO"),tr("Task started"),5,"taskStarted.wav");
                }
                else
                {
                    //task restarted
                    Warning::showWarningSound(tr("TASK INFO"),tr("Task restarted"),5,"taskStarted.wav");
                }
                taskStartTimeVirtual = debateSSSTime(now);
                taskStartTime = now;
                mStartAvailable = true;
            }
            else
            {
                qDebug()<<"Time is not to start";
            }
        }
    }
    if(turnPoints[navTargetIndex].goalReached(center) && navTargetIndex != SSSIndex)
    {
        emit tasktp(navTargetIndex);
        if(navTargetIndex == ESSIndex)
        {
            Warning::showWarningSound(tr("TASK INFO"),tr("ESS completed"),5,"ESSReached.wav");
        }
        if(navTargetIndex<turnPoints.count()-1)
        {
            navTargetIndex ++;
            mNavTargetManuallySelected = false;
            mTurnPointNearWarningActive = false;
            Warning::showWarningSound(tr("TASK INFO"),tr("TP reached"),5,"turnPointReached.wav");

        }
        else
        {
            Warning::showWarningSound(tr("TASK INFO"),tr("Task finished"),5,"goalReached.wav");
        }
    }

    _zoom = turnPoints[navTargetIndex].isClose() | SSSZoom;
}

void Task::prepareFlight()
{
    if(turnPoints.count()==0)return;
    mNavTargetManuallySelected = false;
    for(int tpId=0;tpId<turnPoints.count();tpId++)
    {
        if(tpId>0 && turnPoints.at(tpId).getGoal() == TurnPoint::GoalType::Line)
        {
            turnPoints[tpId].setGoalLinePerpendicular(getGoalLineAngle(tpId));
        }
    }
    if(getTurnpointType(0)==TaskTurnpointType::Takeoff)navTargetIndex = 1;
    else navTargetIndex = 0;

    taskOptimiser.setPTurnPoints(&turnPoints);
    taskOptimiser.setSSSId(SSSIndex);
    taskOptimiser.setESSId(ESSIndex);
    taskOptimiser.computeTree();
}

bool Task::getNavToOptimisedFai() const
{
    return navToOptimisedFai;
}

void Task::setNavToOptimisedFai(bool value)
{
    navToOptimisedFai = value;
    navToSpecial = true;
}

int Task::getTaskFileVersion() const
{
    return taskFileVersion;
}

QTime Task::debateSSSTime(QTime now)
{
    if(taskType == Race)
    {
        return SSSTime;
    }
    if(taskType == TimeGates)
    {
        QTime lastTime = SSSTime;
        foreach (QTime timestamp, timeGates) {
            if(now >= timestamp)
            {
                lastTime = timestamp;
            }
        }
        return lastTime;
    }
    return now;
}

Angle Task::getCourse() const
{
    return course;
}

double Task::getCourseToWp()
{
    if(navToSpecial) {
        qDebug() << "NavToSpecial : " << center.bearingTo( getSpecialTurnpoint().getWaypoint().coordonate() );
        return center.bearingTo( getSpecialTurnpoint().getWaypoint().coordonate() );
    }

    if(turnPoints.size() <= navTargetIndex)return 10;
    return center.bearingTo( turnPoints.at(navTargetIndex).getWaypoint().coordonate() );

}

double Task::getCourseToWpOptimised()
{
    Coord nextNavTarget = getNextNavTarget();
    if(nextNavTarget.getLat().toDouble()==0)return 10;
    return center.bearingTo(getNextNavTarget());
}

double Task::getGoalLineAngle(int tpId)
{
    if(flying)
    {
        return turnPoints.at(tpId).getGoalLinePerpendicular();
    }
    else
    {
        if(tpId < 1)return -1;
        else
        {
            int i;
            //search for the first tp that is more than 10m away from this one
            for(i=tpId-1;i>=0;i--)
            {
                if(turnPoints.at(i).getWaypoint().coordonate().distanceSphere(turnPoints.at(tpId).getWaypoint().coordonate()).toKiloMeters()>0.1)break;
            }
            return turnPoints.at(i).getWaypoint().coordonate().bearingTo(turnPoints.at(tpId).getWaypoint().coordonate());
        }
    }
}

void Task::setCourse(Angle value)
{
    course = value;
    mCourseAvailable = true;
}

QDataStream &operator<<(QDataStream &out, const Task &task)
{
    out<<task.getTaskFileVersion()<<(int)task.getTaskType()<<task.getSSSTime()<<task.getTaskDeadline()<<task.timeGates<<task.getTurnPoints()<<task.getSSSIndex()<<task.getESSIndex();
    return out;
}

QDataStream &operator>>(QDataStream &in, Task &task)
{
    int taskType;
    QTime SSSTime;
    QTime DeadlineTime;
    task.timeGates.clear();
    QList<TurnPoint> turnPoints;
    int SSSIndex = -1;
    int ESSIndex = -1;
    int detectedTaskFileVersion = 0;
    in>>detectedTaskFileVersion;

    if(detectedTaskFileVersion == task.getTaskFileVersion())
    {
        in>>taskType>>SSSTime>>DeadlineTime>>task.timeGates>>turnPoints>>SSSIndex>>ESSIndex;
        task.setTaskType((Task::TaskType)taskType);
    }
    else if(detectedTaskFileVersion == 0)
    {
        // Pre-git format: no taskType field; Waypoint had no description;
        // height and radius were stored as int instead of float.
        in >> SSSTime >> DeadlineTime >> task.timeGates;

        int tpCount = 0;
        in >> tpCount;
        for (int i = 0; i < tpCount; i++) {
            double lat, lon;
            in >> lat >> lon;
            int heightInt, goal, radiusInt;
            QString name;
            in >> heightInt >> name >> goal >> radiusInt;

            Coord coord;
            coord.setLat(lat);
            coord.setLon(lon);
            Waypoint wp;
            wp.setCoordonate(coord);
            wp.setHeight((float)heightInt);
            wp.setName(name);
            TurnPoint tp;
            tp.setWaypoint(wp);
            tp.setGoal((TurnPoint::GoalType)goal);
            tp.setRadiusLengthMeters((float)radiusInt);
            turnPoints.append(tp);
        }

        in >> SSSIndex >> ESSIndex;
        task.setTaskType(Task::Race);
    }
    else return in;
    task.setSSSTime(SSSTime);
    task.setTaskDeadline(DeadlineTime);
    // Set SSSIndex/ESSIndex before TurnPoints so prepareFlight() in setTurnPoints
    // sees valid indices (otherwise SSSIndex=-1 causes runSweeps to loop from i=-1).
    task.setSSSIndex(SSSIndex);
    task.setESSIndex(ESSIndex);
    task.setTurnPoints(turnPoints);
    return in;
}

void Task::suspendPosition()
{
    mPositionSuspended = true;
    mCenterAvailable = mCourseAvailable = false;
    mPositionTime = -1;
    mTurnPointNearWarningActive = false; // a jump after the gap is not a missed TP
}

void Task::resetSourceState()
{
    mPositionSuspended = false;
    mProcessingTime = mPositionTime = -1; mProcessingSegment = 0; mTypedGeometry = false;
    center = Coord(); course = Angle();
    mCenterAvailable = mCourseAvailable = mStartAvailable = false;
    flying = false;
    if (!mNavTargetManuallySelected || navTargetIndex < 0 || navTargetIndex >= turnPoints.count()) {
        navTargetIndex = turnPoints.isEmpty() ? 0 : 1; // existing Takeoff first-TP convention
        mNavTargetManuallySelected = false;
    }
    taskStartTime = taskStartTimeVirtual = recomputeArrivalHeightTime = QTime();
    mTurnPointNearWarningActive = alarm5MinSSSActivated = alarmSSSActivated = false;
    _zoom = false;
    for (TurnPoint &tp : turnPoints) tp.resetGoalState();
    specialTurnpoint.resetGoalState();
    taskOptimiser.resetSourceState();
    // Preserve manual/special/FAI navigation selection and configuration.
    // Its target remains unavailable until current-source results exist.
}

bool Task::bindFlightProcessing(FlightDataRouter &router)
{
    using R = FlightDataRouter;
    using F = FlightDataFrame;
    auto &aircraft = AircraftManager::instance().aircraft;
    if (!router.onOwnerThread() || thread() != router.thread() || aircraft.flightDataRouter() != &router) return false;
    if (mProcessingRouter == &router) return true;
    for (const auto &connection : mProcessingConnections) disconnect(connection);
    mProcessingConnections.clear();
    if (mProcessingRouter || router.transitionToken().origin != FlightSourceOrigin::Live) resetSourceState();
    // Initial LIVE attachment preserves the configured target/progress. Only a
    // fresh routed position may qualify the new timestamped geometry API.
    mPositionTime = mProcessingTime = -1; mProcessingSegment = mProcessingCommit = 0;
    mTypedGeometry = false; mProcessingRouter = &router;
    mReplayConfigurationLocked = router.transitionToken().origin == FlightSourceOrigin::Replay
        || router.replayRestorationPending();
    // Scalar position/course stay on their existing LIVE connections.
    mProcessingConnections << connect(&aircraft, &Aircraft::primaryCompatibilityCommitted, this,
        [this, &aircraft](quint64 commit) {
            if (!mProcessingRouter || !aircraft.flightProcessingAllowed()) return;
            const auto state = aircraft.primaryCompatibilityState();
            if (state.lastCommit.commitId != commit || commit <= mProcessingCommit) return;
            mProcessingCommit = commit;
            mReplayConfigurationLocked = state.lastCommit.source.origin == FlightSourceOrigin::Replay;
            if (state.lastCommit.source.origin == FlightSourceOrigin::Demo) { resetSourceState(); return; }
            const auto &clock = state.lastCommit.time;
            const qint64 time = state.lastCommit.source.origin == FlightSourceOrigin::Live
                ? (clock.hasMeasurementTime ? clock.measurementTimeMs : -1)
                : (clock.hasSourceElapsedTime ? clock.sourceElapsedTimeMs : -1);
            const auto continuity = state.lastCommit.continuity;
            if (!mTypedGeometry || continuity == F::Continuity::Break || continuity == F::Continuity::NoPredecessor
                    || (mProcessingTime >= 0 && (time < mProcessingTime || time - mProcessingTime > 5000)))
                resetSourceState();
            if (time < 0 || !aircraft.available(R::Field::Fix) || !aircraft.available(R::Field::Coordinate)) {
                resetSourceState(); return;
            }
            if (!mProcessingSegment) mProcessingSegment = commit;
            mProcessingTime = time; mTypedGeometry = true;
            if (state.position.stamp.commitId < mProcessingSegment) { mCenterAvailable = false; return; }
            if (aircraft.primaryObservationChanged(R::Field::Coordinate) && time != mPositionTime) {
                setCenter(aircraft.coord()); mPositionTime = time;
            }
            if (!aircraft.available(R::Field::Course) || state.course.stamp.commitId < mProcessingSegment)
                mCourseAvailable = false;
            else if (aircraft.primaryObservationChanged(R::Field::Course)) setCourse(aircraft.course());
            // No checkProgress/doTakeoff or tasktp here. IGC supplies no task
            // association or flight-event evidence to authorize progression.
        }, Qt::DirectConnection);
    mProcessingConnections << connect(&router, &R::sourceResetRequired, this, [this](quint64) {
        if (mProcessingRouter) mReplayConfigurationLocked = mReplayConfigurationLocked
            || mProcessingRouter->transitionToken().origin == FlightSourceOrigin::Replay
            || mProcessingRouter->replayRestorationPending();
        resetSourceState();
    }, Qt::DirectConnection);
    mProcessingConnections << connect(&router, &R::liveRestored, this, [this](quint64) {
        if (mProcessingRouter && mProcessingRouter->liveSideEffectsAllowed()
                && !mProcessingRouter->replayRestorationPending()) mReplayConfigurationLocked = false;
    }, Qt::DirectConnection);
    mProcessingConnections << connect(&router, &R::sourceFieldUnavailable, this, [this](int field) {
        if (field == int(R::Field::Coordinate) || field == int(R::Field::Fix)) {
            if (mProcessingRouter && mProcessingRouter->transitionToken().origin == FlightSourceOrigin::Live)
                suspendPosition();
            else resetSourceState();
        }
        else if (field == int(R::Field::Course)) mCourseAvailable = false;
    }, Qt::DirectConnection);
    mProcessingConnections << connect(&router, &QObject::destroyed, this, [this] { resetSourceState(); }, Qt::DirectConnection);
    return true;
}

Task::SelectedNavigation Task::selectedNavigation()
{
    SelectedNavigation result;
    auto &aircraft = AircraftManager::instance().aircraft;
    if (!mCenterAvailable || !aircraft.flightProcessingAllowed()) return result;
    if (aircraft.usingTypedCompatibility()) {
        if (!mTypedGeometry || !mProcessingRouter || aircraft.flightDataRouter() != mProcessingRouter
                || mPositionTime < 0 || mProcessingTime - mPositionTime > 5000) return result;
        result.sourceTimeMs = mPositionTime;
    } else {
        if (!navigationAvailable() || !mProcessingRouter || mPositionTime < 0) return result;
        const qint64 now = mProcessingRouter->nowMs();
        if (now < mPositionTime || now - mPositionTime > 5000) return result;
        result.sourceTimeMs = mPositionTime;
    }
    if (navToSpecial) {
        if (navToOptimisedFai && !mPFAC->targetAvailable()) return result;
    } else if (navTargetIndex < 0 || navTargetIndex >= turnPoints.count()) return result;
    result.target = getNextNavTarget();
    if (!result.target.isValid() || !std::isfinite(result.target.getLat().toDouble())
            || !std::isfinite(result.target.getLon().toDouble())
            || std::abs(result.target.getLat().toDouble()) > 90
            || std::abs(result.target.getLon().toDouble()) > 180) return result;
    result.distanceWpKm = getDistWp();
    result.distanceGoalKm = navToSpecial ? result.distanceWpKm : getDistGoal();
    result.bearingRadians = center.bearingTo(result.target);
    result.available = std::isfinite(result.distanceWpKm) && result.distanceWpKm >= 0
        && std::isfinite(result.distanceGoalKm) && result.distanceGoalKm >= 0 && std::isfinite(result.bearingRadians);
    return result;
}

bool Task::configurationMutable() const
{
    // Retain the lock if a Replay router is destroyed before this Task. Do not
    // consult another singleton model during static destruction.
    return !mReplayConfigurationLocked && !FlightDataSession::instance().isReplay()
        && !FlightDataSession::instance().replayRestorationPending()
        && (!mProcessingRouter || (mProcessingRouter->transitionToken().origin != FlightSourceOrigin::Replay
            && !mProcessingRouter->replayRestorationPending()));
}
