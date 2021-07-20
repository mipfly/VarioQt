#include "PpgCapacitiveFuel.h"

#include <Application/VarioQSettings.h>

PpgCapacitiveFuel::PpgCapacitiveFuel()
{
    loadMarks();
}

void PpgCapacitiveFuel::addMark(PpgCapacitiveMark mark)
{
    mMarks.append(mark);
    saveMarks();
}

void PpgCapacitiveFuel::addMark()
{
    addMark(mNow);
}

void PpgCapacitiveFuel::removeLastMark()
{
    mMarks.removeLast();
    saveMarks();
}

void PpgCapacitiveFuel::removeAllMarks()
{
    mMarks.clear();
    saveMarks();
}

int PpgCapacitiveFuel::marksCount()
{
    return mMarks.count();
}

PpgCapacitiveMark PpgCapacitiveFuel::now() const
{
    return mNow;
}

void PpgCapacitiveFuel::setNow(const PpgCapacitiveMark &now)
{
    mNow = now;
}

QString PpgCapacitiveFuel::markTextAt(int index)
{
    if(index>=mMarks.count())return QString();
    return QString::number(mMarks.at(index).cActl) + " " +
            QString::number(mMarks.at(index).cDry) + " " +
            QString::number(mMarks.at(index).cWet);
}

void PpgCapacitiveFuel::saveMarks()
{
    VarioQSettings settings;
    settings.remove("PpgCapacitiveFuel/Marks");
    settings.beginWriteArray("PpgCapacitiveFuel/Marks");
    for (int i = 0; i < mMarks.size(); i++) {
        settings.setArrayIndex(i);
        settings.setValue("cDry", mMarks.at(i).cDry);
        settings.setValue("cActl", mMarks.at(i).cActl);
        settings.setValue("cWet", mMarks.at(i).cWet);
    }
    settings.endArray();
}

void PpgCapacitiveFuel::loadMarks()
{
    VarioQSettings settings;
    int size = settings.beginReadArray("PpgCapacitiveFuel/Marks");
    mMarks.clear();
    for (int i = 0; i < size; i++) {
        settings.setArrayIndex(i);
        PpgCapacitiveMark mark;
        mark.cDry = settings.value("cDry",0).toInt();
        mark.cActl = settings.value("cActl",0).toInt();
        mark.cWet = settings.value("cWet",0).toInt();
        mMarks.append(mark);
    }
    settings.endArray();
}
