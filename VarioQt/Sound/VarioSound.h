#ifndef VARIOSOUND_H
#define VARIOSOUND_H

#include "Threads/StoppableThread.h"

#include <alsa/asoundlib.h>
#include <alsa/pcm.h>

#include "VarioMixerFile.h"
#include "UnitsUtils/Speed.h"


class VarioSound : public StoppableThread
{
public:
    VarioSound(QString varioMixerFile = "soundm/default.txt");
    ~VarioSound();
    void playFile(const QString filenameToPlay);
    void setSilent(bool silent);

    void setSinkCmpsOverride(int newSinkCmpsOverride);

    void setClimbCmpsOverride(int newClimbCmpsOverride);

public slots:
    void setCmps(int localCMPS);
    void setConfigFilename(QString name);
    void setSquare(bool square);
protected:
    void run() Q_DECL_OVERRIDE;
private:
    VarioMixerFile mVmf;

    static const int BUFFER_LEN=44100;
    static const int _1MS_LEN = (BUFFER_LEN / 1000);

    signed int mCmps = 0;
    int mConfigFileComputedFreq;

    char const *mDevice = (char*)"default";
    snd_output_t* output = NULL;
    int16_t buffer1Hz[BUFFER_LEN];
    int16_t buffer[BUFFER_LEN];
    int fs = BUFFER_LEN;

    snd_pcm_t* handle;
    snd_pcm_sframes_t frames;

    int sinePos = 0;
    int sineWaveComputedLength=0;
    int beep=0;
    int halfBeep=0;
    int beepActive=0;

    bool mSquare;

    bool mSilent = false;
    bool mSilentZone;

    int mSinkCmpsOverride;
    int mClimbCmpsOverride;

    int mReinitPostscale = 0;

    QString mFileToPlay;
    int mPlayFile=0;

    void computeSineWave1Hz(bool square);
    void computeSineWave(int f, int ms);
    void varioSoundInit();
    void varioSoundTask();
};

#endif // VARIOSOUND_H
