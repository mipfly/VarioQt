#include "FlightSourceStateReset.h"
#include "AircraftManager.h"
#include "FlightDataSession.h"
#include "VarioAverageManager.h"
#include "GlideManager.h"
#include "WindManager.h"
#include "TermalingDetectorManager.h"
#include "ThermalMap.h"
#include "NavigationWaypoint/TaskManager.h"
#include "LK8000OLC/OlcManager.h"
#include <QCoreApplication>
#include <QThread>

void resetSynchronousFlightSourceState()
{
    Q_ASSERT(QCoreApplication::instance());
    Q_ASSERT(QThread::currentThread() == QCoreApplication::instance()->thread());
    Q_ASSERT(!FlightDataSession::instance().allowsFlightSideEffects());
    AircraftManager::instance().resetSourceState();
    VarioAverageManager::instance().resetSourceState();
    GlideManager::instance().resetSourceState();
    WindManager::instance().resetSourceState();
    TermalingDetectorManager::instance().resetSourceState();
    ThermalMap::instance().resetSourceState();
    TaskManager::instance().task.resetSourceState();
    TaskManager::instance().faiAssistCompute.resetSourceState();
    OlcManager::instance().olc.resetSourceState();
}
