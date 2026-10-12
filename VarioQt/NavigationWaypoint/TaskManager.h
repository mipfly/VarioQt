#ifndef TASKMANAGER_H
#define TASKMANAGER_H

#include <QObject>
#include "Avionics/Glider.h"
#include "NavigationUtils/FaiAssistCompute.h"
#include "WaypointManager.h"
#include "Task.h"
#include "TakeoffLocationResolver.h"

class TaskManager : public QObject
{
    Q_OBJECT
    explicit TaskManager(QObject *parent = nullptr);
    virtual ~TaskManager(){}
public:
    static TaskManager & instance()
    {
        static TaskManager instance;
        return instance;
    }
    QString getNearestWpName();
    TakeoffIdentification::LegacyWaypointMatch findNearestWp(const Coord &position) const;

    WaypointManager waypointManager;
    FaiAssistCompute faiAssistCompute;
    Glider glider;
    Task task;
};

#endif // TASKMANAGER_H
