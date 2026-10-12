#ifndef GLIDEMANAGER_H
#define GLIDEMANAGER_H

#include <QObject>
#include "Glide.h"

class GlideManager : public QObject
{
    Q_OBJECT
    explicit GlideManager(QObject *parent = nullptr);
    virtual ~GlideManager() {}
    int mAverageSeconds;
    Glide mGlide;
public:
    static GlideManager & instance()
    {
        static GlideManager instance;
        return instance;
    }

    int averageSeconds() const;
    void setAverageSeconds(int averageSeconds);
    float glide();
    void resetSourceState() { mGlide.resetSourceState(); }
    bool available() const;

signals:
    float glideChanged(float glide);

public slots:
    void setSpeed(Speed speed);
    void setVerticalSpeed(Speed speed);
};

#endif // GLIDEMANAGER_H
