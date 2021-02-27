#ifndef RAWWEBREPLAY_H
#define RAWWEBREPLAY_H

#include <QObject>
#include <QString>
#include <QFile>
#include <QTimer>

class RawWebReplay : public QObject
{
    Q_OBJECT
public:
    RawWebReplay(QString logPath);
    ~RawWebReplay();

private:
    QFile mLogFile;
    QTimer mStepTimer;

signals:
    void logLine(QString line);

private slots:
    void tick();
};

#endif // RAWWEBREPLAY_H
