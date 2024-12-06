#include "VarioSound.h"

#include <alsa/asoundlib.h>
#include <alsa/pcm.h>
#include <math.h>

#include <QDebug>

#include "UnitsUtils/Speed.h"
#include "Hardware/SysGpio.h"

VarioSound::VarioSound(QString varioMixerFile)
{
    mVmf.loadData(varioMixerFile);
    mSilent = false;
    mSquare = true;
    mCmps = 0;
    varioSoundInit();
}

VarioSound::~VarioSound()
{
    qDebug()<<"VarioSound destructed";
    //disable sound to prevend poping sound
    SysGpio soundPower(130,-1);
    soundPower.writePin(0);
}

void VarioSound::computeSineWave1Hz(bool square)
{
    if(square)
    {
        int k;
        for(k = 0; k < BUFFER_LEN / 2; k++) {
            buffer1Hz[k] = INT16_MIN;
        }
        for (k = BUFFER_LEN / 2; k < BUFFER_LEN; k++) {
            buffer1Hz[k] = INT16_MAX;
        }
    }
    else
    {
        int k;
        for(k = 0; k < BUFFER_LEN; k++) {
            buffer1Hz[k] = (int16_t)((sin(2 * M_PI * 1 / fs * k))*(float)INT16_MAX); // sine wave value generation
            //buffer1Hz[k] += (int16_t)((sin(2 * M_PI * 1 / fs * k*2))*(float)INT16_MAX/4); // sine wave value generation
            //buffer1Hz[k] += (int16_t)((sin(2 * M_PI * 1 / fs * k*3))*(float)INT16_MAX/4); // sine wave value generation
            //buffer1Hz[k] += (int16_t)((sin(2 * M_PI * 1 / fs * k*4))*(float)INT16_MAX/4); // sine wave value generation
        }
    }
}

void VarioSound::setCmps(int localCMPS)
{
    mCmps = localCMPS;
    if(mVmf.configured())
    {
        float vSpeedMps = (float)mCmps/100.0;
        int id = mVmf.itIndex(vSpeedMps);
        float ratio = mVmf.ratio(vSpeedMps,id);
        mConfigFileComputedFreq = mVmf.freq(ratio,id);
    }
}

void VarioSound::computeSineWave(int f, int ms)
{
    //return;
    int k;
    ms = ms * _1MS_LEN;
    sineWaveComputedLength = ms;
    for(k = 0; k < sineWaveComputedLength; k++) {
        buffer[k] = buffer1Hz[sinePos];
        sinePos += f;
        if(sinePos >= BUFFER_LEN)
            sinePos = sinePos - BUFFER_LEN;
    }
}

void VarioSound::varioSoundInit()
{
    // ERROR HANDLING
    int err;
    mDevice = "default";
    if((err = snd_pcm_open(&handle, mDevice, SND_PCM_STREAM_PLAYBACK, 0)) < 0) {
        printf("Playback open error: %s\n", snd_strerror(err));
        exit(EXIT_FAILURE);
    }

    if((err = snd_pcm_set_params(
            handle, SND_PCM_FORMAT_S16_LE, SND_PCM_ACCESS_RW_INTERLEAVED, 1, BUFFER_LEN, 1, 100000)) < 0) {
        printf("Playback open error: %s\n", snd_strerror(err));
        exit(EXIT_FAILURE);
    }
    computeSineWave1Hz(mSquare);
}

void VarioSound::playFile(const QString filenameToPlay)
{
    mFileToPlay = filenameToPlay;
    mPlayFile = 1;
}

void VarioSound::setConfigFilename(QString path)
{
    mVmf.loadData(path);
}

void VarioSound::setSquare(bool square)
{
    mSquare = square;
    computeSineWave1Hz(mSquare);
}

void VarioSound::varioSoundTask()
{
    //reinit sound to prevent hang bug
    //happens ~ every 15 minutes
    if(++mReinitPostscale>18000)
    {
        mReinitPostscale = 0;
        snd_pcm_prepare(handle);
    }
    if(mPlayFile)
    {
        qDebug()<<"PLAY:"<<mFileToPlay;
        system(qPrintable(QString("aplay ")+ QString(mFileToPlay) + QString(" &")));
        mPlayFile = 0;
        beep = 0;
    }


    if(mSilent){
        //without sdn_pcm_prepare the sound stream closes and needs to be reopened
        sleep(1);
        snd_pcm_prepare(handle);
        return;
    }


    float vSpeedMps = (float)mCmps/100;
    int i;

    if(!mSilentZone && (vSpeedMps < mVmf.climbToneOffThreshold(mClimbCmpsOverride) && vSpeedMps > mVmf.sinkToneOffThreshol(mSinkCmpsOverride)))
        mSilentZone = true;
    if(mSilentZone && (vSpeedMps > mVmf.climbToneOnThreshold(mClimbCmpsOverride) || vSpeedMps < mVmf.sinkToneOnThreshold(mSinkCmpsOverride)))
        mSilentZone = false;

    if(!mSilentZone)
    {
        VarioMixerFileData sndData = mVmf.mixerData(vSpeedMps);
        int beep = sndData.cycleMs;
        halfBeep = beep * sndData.duty / 100;
        for(i = 10; i <= halfBeep; i += 10) {
            //            printf("%d \r\n", i);
            if(halfBeep - i < 10)
                computeSineWave(mConfigFileComputedFreq, 10 + halfBeep - i);
            else
                computeSineWave(mConfigFileComputedFreq, 10);
            if(frames == -EPIPE)snd_pcm_prepare(handle);
            frames = snd_pcm_writei(handle, buffer, sineWaveComputedLength); // sending values to sound driver
        }
        for(; i <= beep; i += 10) {
            if(beep - i < 10)
                computeSineWave(0, 10 + beep - i);
            else
                computeSineWave(0, 10);
            if(frames == -EPIPE)snd_pcm_prepare(handle);
            frames = snd_pcm_writei(handle, buffer, sineWaveComputedLength); // sending values to sound driver
        }
    }
    else
    {
        computeSineWave(0, 100);
        if(frames == -EPIPE)
            snd_pcm_prepare(handle);
        frames = snd_pcm_writei(handle, buffer, sineWaveComputedLength); // sending values to sound driver
    }
}

void VarioSound::run()
{
    while (!done) {
        varioSoundTask();
    }
}

void VarioSound::setClimbCmpsOverride(int newClimbCmpsOverride)
{
    mClimbCmpsOverride = newClimbCmpsOverride;
}

void VarioSound::setSinkCmpsOverride(int newSinkCmpsOverride)
{
    mSinkCmpsOverride = newSinkCmpsOverride;
}

void VarioSound::setSilent(bool silent)
{
    mSilent = silent;
}
