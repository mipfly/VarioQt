#include "VarioSound.h"

#include <alsa/asoundlib.h>
#include <alsa/pcm.h>
#include <math.h>
#include <cstring>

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
    //disable sound to prevent popping sound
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
            buffer1Hz[k] = (int16_t)((sin(2 * M_PI * 1 / fs * k))*(float)INT16_MAX);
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

float VarioSound::getEnvelopeAmplitude(int sampleIndex, int toneEndSample, int totalSamples)
{
    int attackSamples = ENVELOPE_ATTACK_MS * _1MS_LEN;
    int decaySamples = ENVELOPE_DECAY_MS * _1MS_LEN;
    int releaseSamples = ENVELOPE_RELEASE_MS * _1MS_LEN;

    if (sampleIndex < toneEndSample) {
        // TONE PHASE: Attack -> Decay -> Sustain
        if (sampleIndex < attackSamples) {
            // Attack phase - linear ramp from 0 to 1
            return (float)sampleIndex / (float)attackSamples;
        }
        else if (sampleIndex < attackSamples + decaySamples) {
            // Decay phase - linear ramp from 1.0 to sustain level
            float decayProgress = (float)(sampleIndex - attackSamples) / (float)decaySamples;
            return 1.0f - decayProgress * (1.0f - ENVELOPE_SUSTAIN_LEVEL);
        }
        else {
            // Sustain phase - constant at sustain level
            return ENVELOPE_SUSTAIN_LEVEL;
        }
    }
    else {
        // SILENCE PHASE: Release to zero
        int releaseSample = sampleIndex - toneEndSample;

        if (releaseSample < releaseSamples) {
            // Release phase - linear ramp from sustain level to 0
            float releaseProgress = (float)releaseSample / (float)releaseSamples;
            return ENVELOPE_SUSTAIN_LEVEL * (1.0f - releaseProgress);
        }
        else {
            // Complete silence after release
            return 0.0f;
        }
    }
}

void VarioSound::generateCompleteBeep(int frequency, int toneMs, int totalMs)
{
    int totalSamples = totalMs * _1MS_LEN;
    int toneEndSample = toneMs * _1MS_LEN;

    // Safety check - don't exceed buffer size
    if (totalSamples > BUFFER_LEN) {
        qDebug() << "Warning: beep cycle too long, truncating to" << BUFFER_LEN / _1MS_LEN << "ms";
        totalSamples = BUFFER_LEN;
    }

    // Safety check - ensure tone is long enough for envelope
    int minToneMs = ENVELOPE_ATTACK_MS + ENVELOPE_DECAY_MS + ENVELOPE_RELEASE_MS;
    if (toneMs > 0 && toneMs < minToneMs) {
        qDebug() << "Warning: tone too short for envelope (" << toneMs << "ms), minimum is" << minToneMs << "ms";
    }

    // Do NOT reset phase - maintain phase continuity across cycles to prevent clicks
    // sinePos continues from previous cycle

    // Zero out buffer to prevent artifacts from previous data
    memset(buffer, 0, BUFFER_LEN * sizeof(int16_t));

    // Precompute normalization factor for harmonics
    float normFactor = 0.0f;
    for (int h = 0; h < NUM_HARMONICS; h++) {
        normFactor += HARMONIC_AMPS[h];
    }

    for(int i = 0; i < totalSamples; i++) {
        float sample = 0.0f;

        if (mSquare) {
            // Square wave mode - generate continuously if frequency > 0
            if (frequency > 0) {
                sample = buffer1Hz[sinePos];
                sinePos = (sinePos + frequency) % BUFFER_LEN;
            }
        }
        else {
            // Sine wave mode with additive synthesis - generate continuously if frequency > 0
            if (frequency > 0) {
                for (int h = 0; h < NUM_HARMONICS; h++) {
                    // Use floating-point ratio for inharmonic partials
                    float harmonicPhase = (float)sinePos * HARMONIC_RATIOS[h];

                    // Linear interpolation for better quality with non-integer ratios
                    int pos1 = (int)harmonicPhase % BUFFER_LEN;
                    int pos2 = (pos1 + 1) % BUFFER_LEN;
                    float frac = harmonicPhase - (int)harmonicPhase;

                    float harmonicSample = buffer1Hz[pos1] * (1.0f - frac) + buffer1Hz[pos2] * frac;
                    sample += harmonicSample * HARMONIC_AMPS[h];
                }

                // Normalize
                sample /= normFactor;

                // Advance phase
                sinePos = (sinePos + frequency) % BUFFER_LEN;
            }
        }

        // Apply ADSR envelope to all samples (envelope controls the amplitude entirely)
        float envelope = getEnvelopeAmplitude(i, toneEndSample, totalSamples);
        sample *= envelope;

        // Clamp and store
        if (sample > INT16_MAX) sample = INT16_MAX;
        if (sample < INT16_MIN) sample = INT16_MIN;
        buffer[i] = (int16_t)sample;
    }

    // Write the complete beep cycle to ALSA
    frames = snd_pcm_writei(handle, buffer, totalSamples);

    // Handle ALSA errors
    if (frames < 0) {
        frames = snd_pcm_recover(handle, frames, 0);
        if (frames < 0) {
            qDebug() << "snd_pcm_writei failed:" << snd_strerror(frames);
        }
    }
    else if (frames > 0 && frames < totalSamples) {
        qDebug() << "Short write (expected" << totalSamples << ", wrote" << frames << ")";
    }
}

void VarioSound::varioSoundInit()
{
    qDebug()<<"Initialising sound!";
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
    }

    if(mSilent) {
        //without snd_pcm_prepare the sound stream closes and needs to be reopened
        sleep(1);
        snd_pcm_prepare(handle);
        return;
    }

    float vSpeedMps = (float)mCmps/100;

    if(!mSilentZone && (vSpeedMps < mVmf.climbToneOffThreshold(mClimbCmpsOverride) &&
                         vSpeedMps > mVmf.sinkToneOffThreshol(mSinkCmpsOverride)))
        mSilentZone = true;

    if(mSilentZone && (vSpeedMps > mVmf.climbToneOnThreshold(mClimbCmpsOverride) ||
                        vSpeedMps < mVmf.sinkToneOnThreshold(mSinkCmpsOverride)))
        mSilentZone = false;

    if(!mSilentZone)
    {
        VarioMixerFileData sndData = mVmf.mixerData(vSpeedMps);
        int beepCycleMs = sndData.cycleMs;
        int toneDurationMs = beepCycleMs * sndData.duty / 100;

        // Generate and play complete beep cycle
        generateCompleteBeep(mConfigFileComputedFreq, toneDurationMs, beepCycleMs);
    }
    else
    {
        // Silent zone - just play silence for 100ms
        generateCompleteBeep(0, 0, 100);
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
