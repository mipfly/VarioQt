#ifndef OLCMANAGER_H
#define OLCMANAGER_H

#include <QObject>
#include "olc.h"

class OlcManager : public QObject
{
    Q_OBJECT
    explicit OlcManager(QObject *parent = nullptr);
    virtual ~OlcManager() {}
public:
    OLC olc;
    static OlcManager & instance()
    {
        static OlcManager instance;
        return instance;
    }
};
#endif // OLCMANAGER_H
