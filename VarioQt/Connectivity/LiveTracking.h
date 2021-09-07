#ifndef LIVETRACKING_H
#define LIVETRACKING_H

#include <QObject>
#include <QTimer>
#include <QtNetwork>

class LiveTracking : public QObject
{
    Q_OBJECT
public:
    explicit LiveTracking(QObject *parent = nullptr);
    ~LiveTracking();

    bool liveTrackingEnabled() const;
    void setLiveTrackingEnabled(bool liveTrackingEnabled);

private:
    bool mLiveTrackingEnabled = true;
    QTimer timer;

    QNetworkAccessManager *manager;
    bool managerFinishedState = true;
    QNetworkRequest request;

signals:

public slots:


private slots:
    void updateTimerEvent();
    void managerFinished(QNetworkReply *reply);
};

#endif // LIVETRACKING_H
