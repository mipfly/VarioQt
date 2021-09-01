#ifndef LOCALREPLAY_H
#define LOCALREPLAY_H

#include <QObject>
#include <QString>
#include <QFile>
#include <QTimer>

class LocalReplay : public QObject
{
    QFile rawFile;
    QTimer replayTimer;
    QString lastLine;
    Q_OBJECT
public:
    explicit LocalReplay(QString filename, QObject *parent = nullptr);
    ~LocalReplay();

signals:

private slots:
    void timeout();

};

#endif // LOCALREPLAY_H
