#include "GlideManager.h"

#include "QSettings"

GlideManager::GlideManager(QObject *parent) : QObject(parent)
{
    QSettings settings;
    mAverageSeconds = settings.value("GlideManager/AverageSeconds",10).toInt();
    mGlide.setAverageSeconds(mAverageSeconds);
    connect(&mGlide,&Glide::glideChanged,this,&GlideManager::glideChanged);
}

int GlideManager::averageSeconds() const
{
    return mAverageSeconds;
}

void GlideManager::setAverageSeconds(int averageSeconds)
{
    mAverageSeconds = averageSeconds;
    mGlide.setAverageSeconds(averageSeconds);
    QSettings settings;
    settings.setValue("GlideManager/AverageSeconds",averageSeconds);
}

float GlideManager::glide()
{
    return mGlide.value();
}

void GlideManager::setSpeed(Speed speed)
{
    mGlide.setSpeed(speed);
}

void GlideManager::setVerticalSpeed(Speed speed)
{
    mGlide.setVerticalSpeed(speed);
}
