#ifndef TASKMANAGER_H
#define TASKMANAGER_H

#include <QObject>
#include "Avionics/Glider.h"
#include "NavigationUtils/FaiAssistCompute.h"
#include "Task.h"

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
    FaiAssistCompute faiAssistCompute;
    Glider glider;
    Task task;
};

#endif // TASKMANAGER_H
