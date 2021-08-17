/*
VarioQt
Copyright (C) 2019  SC TechSwarm SRL

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/
#include "VarioMixerFile.h"
#include <QFile>

VarioMixerFile::VarioMixerFile(QString filename, QObject *parent) : QObject(parent)
{
    mNumIntervalSlots = -1;
    loadData(filename);
}

VarioMixerFile::VarioMixerFile(QObject *parent) : QObject(parent)
{
    mNumIntervalSlots = -1;
}

bool VarioMixerFile::loadData(QString filename)
{
    QFile file(filename);
    if(!file.open(QIODevice::ReadOnly | QIODevice::Text))return false;
    int toneIterator = 0;
    while(!file.atEnd())
    {
        QString data = file.readLine();
        data = data.simplified();
        if(data.contains("tone"))
        {
            data = data.right(data.size()-data.indexOf("=")-1);
            QStringList dataTokens = data.split(",");
            mSndData[toneIterator].interval = dataTokens.at(0).toFloat();
            mSndData[toneIterator].freqHz = dataTokens.at(1).toInt();
            mSndData[toneIterator].cycleMs = dataTokens.at(2).toInt();
            mSndData[toneIterator].duty = dataTokens.at(3).toInt();
            toneIterator++;
            mNumIntervalSlots = toneIterator;
        }
        if(data.contains("ClimbToneOnThreshold"))
        {
            mClimbToneOnThreshold = data.right(data.size()-data.indexOf("=")-1).toFloat();
        }
        if(data.contains("ClimbToneOffThreshold"))
        {
            mClimbToneOffThreshold = data.right(data.size()-data.indexOf("=")-1).toFloat();
        }
        if(data.contains("SinkToneOnThreshold"))
        {
            mSinkToneOnThreshold = data.right(data.size()-data.indexOf("=")-1).toFloat();
        }
        if(data.contains("SinkToneOffThreshold"))
        {
            mSinkToneOffThreshol = data.right(data.size()-data.indexOf("=")-1).toFloat();
        }
    }
    //TODO implement std fallback in case of error
    mConfigured = true;
    return true;
}

int VarioMixerFile::itIndex(float vSpeedMps)
{
    if(mNumIntervalSlots == -1)return -1;
    if(vSpeedMps<=-10)return 0;
    for(int i=1;i<mNumIntervalSlots;i++)
    {
        if(vSpeedMps>=mSndData[i-1].interval && vSpeedMps<mSndData[i].interval)return i;
    }
    return mNumIntervalSlots;
}

float VarioMixerFile::ratio(float vSpeedMps, int itIndex)
{
    if(mNumIntervalSlots == -1)return 0;
    if(itIndex == 0)return 0;
    if(itIndex == mNumIntervalSlots)return 0;
    float totalDiff = mSndData[itIndex-1].interval - mSndData[itIndex].interval;
    float intervalToVSpeedDiff = vSpeedMps - mSndData[itIndex].interval;
    float ratio = intervalToVSpeedDiff/totalDiff;
    return ratio;
}

float VarioMixerFile::freq(float ratio, int itIndex)
{
    if(mNumIntervalSlots == -1)return 1000;
    if(itIndex == 0)return mSndData[0].freqHz;
    if(itIndex == mNumIntervalSlots)return mSndData[mNumIntervalSlots-1].freqHz;
    return (mSndData[itIndex-1].freqHz - mSndData[itIndex].freqHz)*ratio + mSndData[itIndex].freqHz;
}

int VarioMixerFile::cycleMs(float ratio, int itIndex)
{
    if(mNumIntervalSlots == -1)return 100;
    if(itIndex == 0)return mSndData[0].cycleMs;
    if(itIndex == mNumIntervalSlots)return mSndData[mNumIntervalSlots-1].cycleMs;
    return (float)(mSndData[itIndex-1].cycleMs - mSndData[itIndex].cycleMs)*ratio + mSndData[itIndex].cycleMs;
}
int VarioMixerFile::duty(float ratio, int itIndex)
{
    if(mNumIntervalSlots == -1)return 50;
    if(itIndex == 0)return mSndData[0].duty;
    if(itIndex == mNumIntervalSlots)return mSndData[mNumIntervalSlots-1].duty;
    return (float)(mSndData[itIndex-1].duty - mSndData[itIndex].duty)*ratio + mSndData[itIndex].duty;
}

VarioMixerFileData VarioMixerFile::mixerData(float vSpeedMps)
{
    VarioMixerFileData ret;
    int itIndexVal = itIndex(vSpeedMps);
    float ratioVal = ratio(vSpeedMps,itIndexVal);
    ret.interval = vSpeedMps;
    ret.freqHz = freq(ratioVal,itIndexVal);
    ret.duty = duty(ratioVal,itIndexVal);
    ret.cycleMs = cycleMs(ratioVal,itIndexVal);
    return ret;
}

bool VarioMixerFile::configured() const
{
    return mConfigured;
}

float VarioMixerFile::climbToneOnThreshold(int climbOverrideCmps) const
{
    if(climbOverrideCmps!=0)return (float)climbOverrideCmps/100+0.01;
    return mClimbToneOnThreshold;
}

float VarioMixerFile::climbToneOffThreshold(int climbOverrideCmps) const
{
    if(climbOverrideCmps!=0)return (float)climbOverrideCmps/100-0.01;
    return mClimbToneOffThreshold;
}

float VarioMixerFile::sinkToneOnThreshold(int sinkOverrideCmps) const
{
    if(sinkOverrideCmps!=0)return (float)sinkOverrideCmps/100-0.01;
    return mSinkToneOnThreshold;
}

float VarioMixerFile::sinkToneOffThreshol(int sinkOverrideCmps) const
{
    if(sinkOverrideCmps!=0)return (float)sinkOverrideCmps/100+0.01;
    return mSinkToneOffThreshol;
}
