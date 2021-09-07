#ifndef LOCALREPLAY_H
#define LOCALREPLAY_H

#include <QObject>
#include <QString>
#include <QFile>
#include <QTimer>

#include "Threads/StoppableThread.h"

class LocalReplay : public StoppableThread
{
    QFile rawFile;
    QTimer replayTimer;
    QStringList lines;
    int linePos = 0;

    Q_OBJECT
public:
    explicit LocalReplay(QString filename);
    ~LocalReplay();
protected:
    void run() Q_DECL_OVERRIDE;

};

#endif // LOCALREPLAY_H
