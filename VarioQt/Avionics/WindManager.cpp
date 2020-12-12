#include "WindManager.h"

#include <QSettings>

#include "Wind.h"

WindManager::WindManager(QObject *parent) : QObject(parent)
{
    QSettings settings;
    wind.setNumAverage(settings.value("WindManager/NumAverage",10).toInt());
    wind.setNumReadings(settings.value("WindManager/NumReadings",200).toInt());
    wind.setDataSpread(settings.value("WindManager/DataSpread",80).toInt());
    wind.setRmsError(settings.value("WindManager/RmsError",3.5).toFloat());
}

void WindManager::setNumAverage(int avg)
{
    QSettings settings;
    wind.setNumAverage(avg);
    settings.setValue("WindManager/NumAverage",avg);
}

int WindManager::numAverage()
{
    return wind.numAverage();
}

void WindManager::setNumReadings(int read)
{
    QSettings settings;
    wind.setNumReadings(read);
    settings.setValue("WindManager/NumReadings",read);
}

int WindManager::numReadings()
{
    return wind.numReadings();
}

void WindManager::setRmsError(float error)
{
    QSettings settings;
    wind.setRmsError(error);
    settings.setValue("WindManager/RmsError",error);
}

float WindManager::getRmsError()
{
    return wind.rmsError();
}

void WindManager::setDataSpread(int spread)
{
    QSettings settings;
    wind.setDataSpread(spread);
    settings.setValue("WindManager/DataSpread",spread);
}

int WindManager::dataSpread()
{
    return wind.dataSpreed();
}
