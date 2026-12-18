#ifndef VARIOSOUND_H
#define VARIOSOUND_H

#include "Threads/StoppableThread.h"
#include "VarioAudioInput.h"
#include "AudioQuiescence.h"
#include "Avionics/FlightWarningToken.h"

#ifndef Q_OS_WIN
#include <alsa/asoundlib.h>
#include <alsa/pcm.h>
#endif

#include <QHash>
#include <QVector>
#include <atomic>
#include <QMutex>
#include <QElapsedTimer>

#include "VarioMixerFile.h"
#include "UnitsUtils/Speed.h"


class VarioSound : public StoppableThread
{
public:
    VarioSound(QString varioMixerFile = "soundm/default.txt");
    ~VarioSound();
    void stop() { mStopRequested.store(true); mAudioInput.shutdown(); }
    VarioAudioInput &audioInput() { return mAudioInput; }
    bool systemAudioAllowed() const;
    void playFile(const QString filenameToPlay);
    void playFlightFile(const QString &filename, FlightWarningToken producer);
    using DropState = AudioQuiescence::State;
    using Quiescence = AudioQuiescence;
    bool requestReplayQuiescence(quint64 request);
    Quiescence replayQuiescence();
    bool releaseReplayQuiescence(quint64 request);
    void setSilent(bool silent);

    // Output level 0..100, applied as a software gain on the generated samples.
    // The ALSA "Master" softvol control is locked while we hold the PCM open and
    // silently rejects writes, so scaling here is the only reliable path.
    void setVolumePercent(int percent);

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
    VarioAudioInput mAudioInput;
    VarioAudioInput::Snapshot mAudioTicket;
    quint64 mToneRevision = 0;
    std::atomic<quint64> mLiveReplayRevision{0};
    quint64 mAlertReplayRevision = 0;
    FlightWarningToken mAlertProducer;
    bool mFlightAlert = false;
    Quiescence mQuiescence;
    std::atomic<bool> mQuiescenceHeld{false};
    bool serviceReplayQuiescence(QMutexLocker *lock);
    void discardRetiredReplayAlerts();
    bool mDemoTone = false;
    bool toneAllowed() const;
    bool writeAudio(int samples, bool tone, QMutexLocker *lock);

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
    int mConfigFileComputedFreq = 0;

    char const *mDevice = (char*)"default";
#ifndef Q_OS_WIN
    snd_output_t* output = NULL;
#else
    void* output = NULL;
#endif
    int16_t buffer1Hz[BUFFER_LEN];
    int16_t buffer[BUFFER_LEN];
    int fs = BUFFER_LEN;

    // True when ALSA's default PCM is the "file" plugin -- the simulator writes
    // the mixer output to a FIFO instead of a sound card.
    bool mPcmIsFile = false;

#ifndef Q_OS_WIN
    snd_pcm_t* handle = nullptr;
#else
    void* handle = nullptr;
#endif
    // Serialize setters, mixer configuration, waveform and alert handoff.
    QMutex mStateMutex;
    std::atomic<bool> mStopRequested{false};
    QElapsedTimer mDesktopCycleTimer;
    void paceDesktopAudio(int samples);

#ifndef Q_OS_WIN
    snd_pcm_sframes_t frames;
#else
    long frames = 0;
#endif

    // Output level as a gain (0..1) applied to generated samples. Written from
    // the main thread (setVolumePercent), read from the audio thread.
    float mVolumeScale = 1.0f;

    /* Beep gain while an alert is mixed on top. The alerts all peak at 0 dBFS, and
       the beep is a constant-amplitude waveform, so at 0.5 the sum saturated on
       alert peaks — 13570 hard-clipped samples across the alert set. 0.25 leaves
       the 3.5 dB that measurement showed was missing. */
    static constexpr float BEEP_DUCK = 0.25f;

    /* Headroom on the generated tone, before the volume setting. The MAX98357A's
       gain is fixed in hardware (GAIN_SLOT strap) and there is no analog
       attenuator, so this and the volume percentage are the only things keeping
       the tone off the amplifier's rail. Lower it to cut beep power: the amp runs
       at its ceiling on every beep at high volume, and power tracks level^2 once
       out of clipping. 1.0 preserves the current output level. */
    static constexpr float TONE_HEADROOM = 1.0f;
    bool alertPlaying() const { return mWavData && mWavPos < mWavLen; }

    int sinePos = 0;

    bool mSquare;
    bool mSilent = false;
    bool mSilentZone = false;

    int mSinkCmpsOverride = 0;
    int mClimbCmpsOverride = 0;

    int mReinitPostscale = 0;

    // True while the PCM is stopped so the amplifier can idle. See idleStream().
    bool mStreamIdle = false;

    QString mFileToPlay;
    int mPlayFile = 0;

    // Alerts are pre-decoded to mono at the stream rate and cached, then mixed
    // into the output (scaled by mVolumeScale) — no aplay, no ALSA volume.
    QHash<QString, QVector<qint16>> mWavCache;
    const qint16 *mWavData = nullptr; // -> data of a cached vector, or null
    int mWavLen = 0;
    int mWavPos = 0;

    bool loadWav(const QString &path, QVector<qint16> &out);
    void loadWavCache();
    void mixActiveWav(int16_t *buf, int n);

    void computeSineWave1Hz(bool square);
    float getEnvelopeAmplitude(int sampleIndex, int toneEndSample, int totalSamples);
    void generateCompleteBeep(int frequency, int toneMs, int totalMs, QMutexLocker *stateLock);
    void idleStream();
    void resumeStream();
#if !defined(VARIOQT_DESKTOP) && !defined(Q_OS_WIN)
    /* The instrument's PCM goes through dmix, which keeps the I2S hardware
       running (and filling silence) while any client holds the PCM open, even
       after snd_pcm_drop(). So an idle stream is closed, not only dropped,
       and reopened on the next sound. True while it is closed that way. */
    bool mPcmClosed = false;
    bool openDevicePcm();
#endif
    void varioSoundInit();
    void varioSoundTask();
};

#endif // VARIOSOUND_H
