#ifdef VARIOQT_DESKTOP_IGC
#include "Desktop/DesktopIgc.h"
#endif
#include "Avionics/FlightDataSession.h"
#include <QDebug>
#include <QTimer>
#include "SoundManager.h"
#include "DemoAudioAdapter.h"

#include "Application/VarioQSettings.h"
#include <QString>

#include "SoundManagerFiles.h"
#include "Hardware/SysGpio.h"

SoundManager::SoundManager(QObject *parent) : QObject(parent),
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
#ifndef VARIOQT_DESKTOP
    mVarioSound.start();
#endif
    // Volume is applied as a software gain inside VarioSound (the ALSA softvol
    // control is locked while the PCM is open — see VarioSound::setVolumePercent).
    mVarioSound.setVolumePercent(mVolumePercentage);
    mVarioSound.audioInput().setDemoVolume(mVolumePercentage);

    doSilentOrFlyingChanged();

    mVarioSound.setClimbCmpsOverride(mClimbCmpsOverride);
    mVarioSound.setSinkCmpsOverride(mSinkCmpsOverride);
#ifdef VARIOQT_DESKTOP
    mTesting = false;
    mTestCmps = 0;
    mVarioSound.setCmps(0);
#ifdef VARIOQT_DESKTOP_IGC
    if (!DesktopIgc::requested())
#endif
        mVarioSound.start();
#endif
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
    if (!FlightDataSession::instance().allowsFlightSideEffects()) return;
    mFlying = true;
    doSilentOrFlyingChanged();
}

void SoundManager::land()
{
    if (!FlightDataSession::instance().allowsFlightSideEffects()) return;
    mFlying = false;
    doSilentOrFlyingChanged();
}

void SoundManager::setTas(float tasKmh)
{
    if (!FlightDataSession::instance().allowsFlightSideEffects()) return;
    float kmhDiff = tasKmh - 40;
    if(kmhDiff<0)kmhDiff = 0;
    mVarioSound.setVolumePercent(mVolumePercentage + (int)(kmhDiff * mTasCompensation));
}

void SoundManager::setCmps(int cmps)
{
    if (!FlightDataSession::instance().allowsFlightSideEffects()) return;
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
    if (!mVarioSound.systemAudioAllowed()) return;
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
    mDemoAudio.reset();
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
    mVarioSound.setVolumePercent(volumePercentage);
    mVarioSound.audioInput().setDemoVolume(volumePercentage);

    // There is no amplifier enable to toggle here: the MAX98357A's SD_MODE is
    // strapped to VBAT through R38, so the part is powered whenever the battery
    // is. Volume 0 simply produces silence, and VarioSound then stops the PCM,
    // which is what actually lets the amplifier idle.
}

bool SoundManager::bindDemoAudio(DemoService &service, FlightDataRouter &router) {
    if (mDemoAudio) return false;
    mDemoAudio.reset(new DemoAudioAdapter(service,router,mVarioSound.audioInput()));
    return mDemoAudio->bound();
}

void SoundManager::playFlightFile(QString filename, FlightWarningToken producer)
{
    mVarioSound.playFlightFile("resources/sounds/"+filename,producer);
}

bool SoundManager::requestReplayAudioQuiescence(quint64 request) { return mVarioSound.requestReplayQuiescence(request); }
AudioQuiescence SoundManager::replayAudioQuiescence() { return mVarioSound.replayQuiescence(); }
bool SoundManager::releaseReplayAudioQuiescence(quint64 request) { return mVarioSound.releaseReplayQuiescence(request); }
