#include "SoundManager.h"

#include "Application/VarioQSettings.h"
#include <QString>

#include "SoundManagerFiles.h"
#include "Hardware/SysGpio.h"

SoundManager::SoundManager(QObject *parent) : QObject(parent),
#ifndef __ARMEL__
    mSoundMixer("Master"),
#else
    mSoundMixer("Power Amplifier"),
#endif
    mVarioSound()
{
    VarioQSettings settings;
    mVolumePercentage = settings.value("SoundManager/volume",20).toInt();
    mClimbCmpsOverride = settings.value("SoundManager/ClimbCmpsOverride",0).toInt();
    mSinkCmpsOverride = settings.value("SoundManager/SinkCmpsOverride",0).toInt();

    mSquare = settings.value("SoundManager/square",false).toBool();
    mConfigFile = settings.value("SoundManager/configFile",SoundManagerFiles::defaultFile()).toString();
    mSilentOnGround = settings.value("SoundManager/silentOnGround",true).toBool();
    mTasCompensation = settings.value("SoundManager/tasCompensation",0).toFloat();

    mVarioSound.setConfigFilename(SoundManagerFiles::fileToFullPath(mConfigFile));
    mVarioSound.setSquare(mSquare);
    mVarioSound.start();
    mSoundMixer.setVolume(mVolumePercentage);
    doSilentOrFlyingChanged();

    mVarioSound.setClimbCmpsOverride(mClimbCmpsOverride);
    mVarioSound.setSinkCmpsOverride(mSinkCmpsOverride);
}

int SoundManager::climbCmpsOverride() const
{
    return mClimbCmpsOverride;
}

void SoundManager::setClimbCmpsOverride(int newClimbCmpsOverride)
{
    mClimbCmpsOverride = newClimbCmpsOverride;
    VarioQSettings settings;
    settings.setValue("SoundManager/ClimbCmpsOverride",newClimbCmpsOverride);
    mVarioSound.setClimbCmpsOverride(mClimbCmpsOverride);
}

int SoundManager::sinkCmpsOverride() const
{
    return mSinkCmpsOverride;
}

void SoundManager::setSinkCmpsOverride(int newSinkCmpsOverride)
{
    mSinkCmpsOverride = newSinkCmpsOverride;
    VarioQSettings settings;
    settings.setValue("SoundManager/SinkCmpsOverride",newSinkCmpsOverride);
    mVarioSound.setSinkCmpsOverride(mSinkCmpsOverride);
}

void SoundManager::doSilentOrFlyingChanged()
{
    if(mSilentOnGround && !mFlying)mVarioSound.setSilent(true);
    else mVarioSound.setSilent(false);
}

void SoundManager::takeOff()
{
    mFlying = true;
    doSilentOrFlyingChanged();
}

void SoundManager::land()
{
    mFlying = false;
    doSilentOrFlyingChanged();
}

void SoundManager::setTas(float tasKmh)
{
    float kmhDiff = tasKmh - 40;
    if(kmhDiff<0)kmhDiff = 0;
    mSoundMixer.setVolume(mVolumePercentage + kmhDiff * mTasCompensation);
}

void SoundManager::setCmps(int cmps)
{
    if(!mTesting)mVarioSound.setCmps(cmps);
}

float SoundManager::tasCompensation() const
{
    return mTasCompensation;
}

void SoundManager::setTasCompensation(float tasCompensation)
{
    mTasCompensation = tasCompensation;
    VarioQSettings settings;
    settings.setValue("SoundManager/tasCompensation",tasCompensation);
}

void SoundManager::playFile(QString filename)
{
    mVarioSound.playFile("resources/sounds/"+filename);
}

bool SoundManager::silentOnGround() const
{
    return mSilentOnGround;
}

void SoundManager::setSilentOnGround(bool silentOnGround)
{
    mSilentOnGround = silentOnGround;
    VarioQSettings settings;
    settings.setValue("SoundManager/silentOnGround",silentOnGround);
    doSilentOrFlyingChanged();
}

QString SoundManager::configFile() const
{
    return mConfigFile;
}

void SoundManager::setConfigFile(const QString &configFile)
{
    mConfigFile = configFile;
    VarioQSettings settings;
    settings.setValue("SoundManager/configFile",configFile);
    mVarioSound.setConfigFilename(SoundManagerFiles::fileToFullPath(configFile));
}

bool SoundManager::square() const
{
    return mSquare;
}

void SoundManager::setSquare(bool square)
{
    mSquare = square;
    VarioQSettings settings;
    settings.setValue("SoundManager/square",square);
    mVarioSound.setSquare(square);
}

SoundManager::~SoundManager()
{
    mVarioSound.stop();
    mVarioSound.wait();
}

int SoundManager::volumePercentage() const
{
    return mVolumePercentage;
}

void SoundManager::setVolumePercentage(int volumePercentage)
{
    mVolumePercentage = volumePercentage;
    VarioQSettings settings;
    settings.setValue("SoundManager/volume",volumePercentage);
    mSoundMixer.setVolume(volumePercentage);

    if(volumePercentage == 0)
    {
        SysGpio soundPower(130,-1);
        soundPower.writePin(0);
    }
    else
    {
        SysGpio soundPower(130,-1);
        soundPower.writePin(1);
    }
}
