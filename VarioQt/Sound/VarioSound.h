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

    static const int BUFFER_LEN = 48000;
    static const int _1MS_LEN = (BUFFER_LEN / 1000);

    // Harmonic configuration for additive synthesis
    // Using inharmonic ratios for maximum distinctiveness between climb rates
    // These create a bell-like/metallic timbre that changes significantly with frequency
    static const int NUM_HARMONICS = 4;
    const float HARMONIC_RATIOS[NUM_HARMONICS] = {1.0f, 3.0f, 5.0f, 7.0f};
    const float HARMONIC_AMPS[NUM_HARMONICS] = {0.7f, 1.0f, 0.8f, 0.6f};

    // ADSR envelope times in milliseconds
    static const int ENVELOPE_ATTACK_MS = 8;
    static const int ENVELOPE_DECAY_MS = 15;
    static const int ENVELOPE_RELEASE_MS = 10;
    const float ENVELOPE_SUSTAIN_LEVEL = 0.95f;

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

    bool mSquare;
    bool mSilent = false;
    bool mSilentZone;

    int mSinkCmpsOverride;
    int mClimbCmpsOverride;

    int mReinitPostscale = 0;

    QString mFileToPlay;
    int mPlayFile = 0;

    void computeSineWave1Hz(bool square);
    float getEnvelopeAmplitude(int sampleIndex, int toneEndSample, int totalSamples);
    void generateCompleteBeep(int frequency, int toneMs, int totalMs);
    void varioSoundInit();
    void varioSoundTask();
};

#endif // VARIOSOUND_H
