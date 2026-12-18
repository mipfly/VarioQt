#ifdef VARIOQT_DESKTOP_IGC
#include "Desktop/DesktopIgc.h"
#endif
#include "Avionics/FlightDataSession.h"
#include "VarioSound.h"

#ifndef Q_OS_WIN
#include <alsa/asoundlib.h>
#include <alsa/pcm.h>
#endif
#ifndef _USE_MATH_DEFINES
#define _USE_MATH_DEFINES
#endif
#include <math.h>
#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif
#include <cstring>

#include <QDebug>
#include <QDir>
#include <QFile>

#include "UnitsUtils/Speed.h"
#include "Hardware/SysGpio.h"

VarioSound::VarioSound(QString varioMixerFile)
{
    mVmf.loadData(varioMixerFile);
#ifdef VARIOQT_DESKTOP
    mConfigFileComputedFreq = 0;
    mSilentZone = false;
    mSinkCmpsOverride = mClimbCmpsOverride = 0;
#endif
    mSilent = false;
    mSquare = true;
    mCmps = 0;
    varioSoundInit();
    loadWavCache();
}

// Decode a 16-bit PCM WAV, downmix to mono and resample to our stream rate
// (BUFFER_LEN Hz). Returns false on anything we can't handle.
bool VarioSound::loadWav(const QString &path, QVector<qint16> &out)
{
    QFile f(path);
    if(!f.open(QIODevice::ReadOnly)) return false;
    const QByteArray d = f.readAll();
    if(d.size() < 44) return false;
    const uchar *p = (const uchar*)d.constData();
    if(memcmp(p, "RIFF", 4) || memcmp(p+8, "WAVE", 4)) return false;

    int channels = 1, sampleRate = BUFFER_LEN, bits = 16;
    const uchar *data = nullptr; int dataLen = 0;
    // Walk the chunk list ('fmt ' and 'data' can be in any order / have extras).
    int pos = 12;
    while(pos + 8 <= d.size()) {
        const uchar *c = p + pos;
        quint32 clen = c[4] | (c[5]<<8) | (c[6]<<16) | ((quint32)c[7]<<24);
        const uchar *body = c + 8;
        if(!memcmp(c, "fmt ", 4) && clen >= 16) {
            channels   = body[2] | (body[3]<<8);
            sampleRate = body[4] | (body[5]<<8) | (body[6]<<16) | ((quint32)body[7]<<24);
            bits       = body[14] | (body[15]<<8);
        } else if(!memcmp(c, "data", 4)) {
            data = body;
            dataLen = (pos + 8 + (int)clen <= d.size()) ? (int)clen : d.size() - pos - 8;
        }
        pos += 8 + clen + (clen & 1); // chunks are word-aligned
    }
    if(!data || bits != 16 || channels < 1 || sampleRate < 1 || dataLen < 2) return false;

    // Downmix to mono at the source rate.
    const qint16 *s = (const qint16*)data;
    const int srcFrames = dataLen / (2 * channels);
    QVector<qint16> mono(srcFrames);
    for(int i = 0; i < srcFrames; i++) {
        int acc = 0;
        for(int c = 0; c < channels; c++) acc += s[i*channels + c];
        mono[i] = (qint16)(acc / channels);
    }

    if(sampleRate == BUFFER_LEN) { out = mono; return true; }

    // Linear resample to BUFFER_LEN Hz.
    const long long dstFrames = (long long)srcFrames * BUFFER_LEN / sampleRate;
    out.resize((int)dstFrames);
    for(long long j = 0; j < dstFrames; j++) {
        double srcPos = (double)j * sampleRate / BUFFER_LEN;
        int i0 = (int)srcPos;
        int i1 = (i0 + 1 < srcFrames) ? i0 + 1 : i0;
        double frac = srcPos - i0;
        out[(int)j] = (qint16)(mono[i0] * (1.0 - frac) + mono[i1] * frac);
    }
    return true;
}

// Pre-load every alert into RAM once (mono, our stream rate) so playback needs
// no disk I/O, no external aplay process, and no ALSA volume control.
void VarioSound::loadWavCache()
{
    const QString dir = "resources/sounds";
    const QStringList files = QDir(dir).entryList(QStringList() << "*.wav", QDir::Files);
    for(const QString &fn : files) {
        QVector<qint16> buf;
        const QString path = dir + "/" + fn;
        if(loadWav(path, buf) && !buf.isEmpty())
            mWavCache.insert(path, buf);
    }
}

// Mix the currently-playing alert (scaled by the same software volume as the
// vario tone) on top of buf, advancing the playback position.
void VarioSound::mixActiveWav(int16_t *buf, int n)
{
    if(!mWavData || mWavPos >= mWavLen) return;
    for(int i = 0; i < n && mWavPos < mWavLen; i++) {
        int v = (int)buf[i] + (int)(mWavData[mWavPos++] * mVolumeScale);
        if(v > INT16_MAX) v = INT16_MAX;
        if(v < INT16_MIN) v = INT16_MIN;
        buf[i] = (int16_t)v;
    }
    if(mWavPos >= mWavLen) { mWavData = nullptr; mWavLen = 0; mWavPos = 0; }
}

void VarioSound::setVolumePercent(int percent)
{
    QMutexLocker lock(&mStateMutex);
    // Apply the level as a gain on our own generated samples rather than via the
    // ALSA "Master" softvol control: while this thread holds the softvol PCM open
    // that control is locked and rejects writes from every mixer handle (ours and
    // amixer alike), so setting it "took" only intermittently. Scaling the buffer
    // here is deterministic and lands on the next beep cycle. Written from the
    // main thread and read from the audio thread under mStateMutex.
    if(percent < 0) percent = 0;
    if(percent > 100) percent = 100;
    mVolumeScale = (float)percent / 100.0f;
}

VarioSound::~VarioSound()
{
#ifdef VARIOQT_DESKTOP
    // Join before closing a fallback/desktop PCM still used by the worker.
    stop();
    wait();
#endif
    qDebug()<<"VarioSound destructed";
    // No amplifier enable to drive: the MAX98357A's SD_MODE is strapped to VBAT
    // through R38 (1M), which also selects its (L+R)/2 mono mode. The only way to
    // idle the part is to stop BCLK/LRCLK, which idleStream() does.
    idleStream();
#if defined(VARIOQT_DESKTOP) && !defined(Q_OS_WIN)
    if (handle) snd_pcm_close(handle);
#endif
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
    const auto &session = FlightDataSession::instance();
    const quint64 revision = session.replayIsolationRevision();
    if (!session.allowsFlightSideEffects()) return;
    QMutexLocker lock(&mStateMutex);
    if (revision != session.replayIsolationRevision() || !session.allowsFlightSideEffects()) return;
    mAudioInput.freshLive();
    mLiveReplayRevision = revision;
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
    Q_UNUSED(totalSamples);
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

void VarioSound::generateCompleteBeep(int frequency, int toneMs, int totalMs, QMutexLocker *stateLock)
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

    // Zero only the part we are about to write. This used to clear all 96 KB of
    // the buffer on every tick to fill 9.6 KB of it.
    memset(buffer, 0, totalSamples * sizeof(int16_t));

    // Precompute normalization factor for harmonics
    float normFactor = 0.0f;
    for (int h = 0; h < NUM_HARMONICS; h++) {
        normFactor += HARMONIC_AMPS[h];
    }

    // Duck the beep while an alert is mixed in, so the two summed at full volume
    // don't saturate (and the alert stays clearly audible over the tone).
    const float gain = mDemoTone ? mAudioInput.demoVolume() : mVolumeScale;
    const float beepScale = gain * (alertPlaying() ? BEEP_DUCK : 1.0f) * TONE_HEADROOM;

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

        // Output level (volume knob), plus alert ducking — see beepScale above.
        sample *= beepScale;

        // Clamp and store
        if (sample > INT16_MAX) sample = INT16_MAX;
        if (sample < INT16_MIN) sample = INT16_MIN;
        buffer[i] = (int16_t)sample;
    }

    writeAudio(totalSamples, frequency > 0, stateLock);
}

/* Stop the PCM when there is nothing to play. Dropping the stream stops BCLK and
   LRCLK, and the MAX98357A powers its output stage down when it sees no clocks —
   the only idle control this board has. Writing silence forever, as this used to
   do, keeps the amplifier, the codec and the I2S DMA awake around the clock. */
void VarioSound::idleStream()
{
#ifdef VARIOQT_DESKTOP
    if (!handle) return;
#endif
    if(mStreamIdle)return;

    /* Ask ALSA what state the stream is in first. snd_pcm_drop() does not
       return an error when the PCM was never set up -- it asserts, and an
       assert inside libasound aborts the whole instrument. A write that failed
       in a way snd_pcm_recover() could not repair leaves the stream exactly
       there, so the vario going quiet after such a failure was enough to take
       the process down. */
    /* ALSA's file plugin flushes its write buffer inside snd_pcm_drop() and
       then asserts the buffer came out empty:

           pcm_file.c:531  snd_pcm_file_drop: assert(file->wbuf_used_bytes == 0)

       When the far end is a FIFO that is momentarily full, the flush cannot
       complete, the assertion fails and libasound aborts the process. Dropping
       is only here to stop BCLK and LRCLK so the MAX98357A powers its output
       stage down; a PCM that writes to a file has no amplifier to idle, so
       there is nothing to do and nothing worth crashing over. */
#ifdef Q_OS_WIN
    mStreamIdle = true;
    return;
#else
    if(mPcmIsFile)
    {
        mStreamIdle = true;
        return;
    }

    const snd_pcm_state_t st = snd_pcm_state(handle);
    if(st == SND_PCM_STATE_OPEN || st == SND_PCM_STATE_DISCONNECTED)
    {
        qWarning() << "VarioSound: cannot idle, PCM state" << int(st);
        mStreamIdle = true;
        return;
    }

    const int err = snd_pcm_drop(handle);
    if(err < 0)
        qWarning() << "VarioSound: snd_pcm_drop failed:" << snd_strerror(err);
#ifndef VARIOQT_DESKTOP
    /* Dropping stops only this client: dmix keeps the hardware PCM, and with
       it BCLK/LRCLK, the audio PLL, the I2S DMA and the amplifier, running
       until the last client closes (measured: about 4.5 mA at 4.2 V). VarioQt
       is the only client, so closing here really stops the clocks. */
    snd_pcm_close(handle);
    handle = nullptr;
    mPcmClosed = true;
#endif
    mStreamIdle = true;
#endif
}

void VarioSound::resumeStream()
{
#ifdef VARIOQT_DESKTOP
    if (!handle) return;
#endif
#ifdef Q_OS_WIN
    return;
#else
    if(!mStreamIdle)return;
    if(mPcmIsFile)          // never dropped, so there is nothing to prepare
    {
        mStreamIdle = false;
        return;
    }
#ifndef VARIOQT_DESKTOP
    if(mPcmClosed)
    {
        // A freshly opened and configured PCM is already prepared. If the
        // open fails the stream stays idle and the next sound tries again.
        if(!openDevicePcm())
            return;
        mPcmClosed = false;
        mStreamIdle = false;
        return;
    }
#endif
    const int err = snd_pcm_prepare(handle);
    if(err < 0)
    {
        // Leave the stream marked idle: claiming it is live when prepare failed
        // sends the next idleStream() at a PCM that was never set up.
        qWarning() << "VarioSound: snd_pcm_prepare failed:" << snd_strerror(err);
        return;
    }
    mStreamIdle = false;
#endif
}

void VarioSound::varioSoundInit()
{
#ifdef VARIOQT_DESKTOP_IGC
    if (DesktopIgc::requested()) { computeSineWave1Hz(mSquare); return; }
#endif
#ifdef Q_OS_WIN
    qWarning() << "Windows Desktop audio output disabled; UI remains available";
    computeSineWave1Hz(mSquare);
#elif defined(VARIOQT_DESKTOP)
    // Keep the same synthesis/mixer with a real PCM, or ALSA's null sink.
    auto openPcm = [this](const char *device) {
        int err = snd_pcm_open(&handle, device, SND_PCM_STREAM_PLAYBACK, 0);
        if (err >= 0) {
            err = snd_pcm_set_params(handle, SND_PCM_FORMAT_S16_LE,
                                     SND_PCM_ACCESS_RW_INTERLEAVED, 1,
                                     BUFFER_LEN, 1, 100000);
            if (err >= 0) return true;
            snd_pcm_close(handle);
        }
        handle = nullptr;
        qWarning() << "Desktop PCM unavailable:" << device << snd_strerror(err);
        return false;
    };
    if (!openPcm("default")) {
        if (!openPcm("null"))
            qWarning() << "Desktop audio output disabled; UI remains available";
    }
    if (handle) {
        mPcmIsFile = (snd_pcm_type(handle) == SND_PCM_TYPE_FILE);
    }
    computeSineWave1Hz(mSquare);
#else
    qDebug()<<"Initialising sound!";
    mDevice = "default";
    if(!openDevicePcm())
        exit(EXIT_FAILURE);
    if(mPcmIsFile)
        qDebug() << "Sound: ALSA default is the file plugin (simulator capture)";
    computeSineWave1Hz(mSquare);
#endif
}

#if !defined(VARIOQT_DESKTOP) && !defined(Q_OS_WIN)
/* Opens and configures the instrument's PCM (mDevice); on failure nothing is
   left open and handle is null. Used at start-up and after an idle close. */
bool VarioSound::openDevicePcm()
{
    int err;
    if((err = snd_pcm_open(&handle, mDevice, SND_PCM_STREAM_PLAYBACK, 0)) < 0) {
        printf("Playback open error: %s\n", snd_strerror(err));
        handle = nullptr;
        return false;
    }
    mPcmIsFile = (snd_pcm_type(handle) == SND_PCM_TYPE_FILE);
    if((err = snd_pcm_set_params(
             handle, SND_PCM_FORMAT_S16_LE, SND_PCM_ACCESS_RW_INTERLEAVED, 1, BUFFER_LEN, 1, 100000)) < 0) {
        printf("Playback open error: %s\n", snd_strerror(err));
        snd_pcm_close(handle);
        handle = nullptr;
        return false;
    }
    return true;
}
#endif

void VarioSound::playFile(const QString filenameToPlay)
{
    const auto &session = FlightDataSession::instance();
    const quint64 revision = session.replayIsolationRevision();
    if (!systemAudioAllowed()) return;
    QMutexLocker lock(&mStateMutex);
    if (revision != session.replayIsolationRevision() || !systemAudioAllowed()) return;
    mFlightAlert = false;
    mAlertReplayRevision = revision;
    mFileToPlay = filenameToPlay;
    mPlayFile = 1;
}

void VarioSound::setConfigFilename(QString path)
{
    QMutexLocker lock(&mStateMutex);
    mVmf.loadData(path);
}

void VarioSound::setSquare(bool square)
{
    QMutexLocker lock(&mStateMutex);
    mSquare = square;
    computeSineWave1Hz(mSquare);
}

void VarioSound::varioSoundTask()
{
    QMutexLocker lock(&mStateMutex);
#ifdef VARIOQT_DESKTOP
    mDesktopCycleTimer.start();
    if (!handle) {
        lock.unlock();
        usleep(100000);
        return;
    }
#endif
    if (serviceReplayQuiescence(&lock)) { lock.unlock(); usleep(100000); return; }
    discardRetiredReplayAlerts();
    mAudioTicket = mAudioInput.snapshot();
    mDemoTone = mAudioTicket.mode == VarioAudioInput::Mode::Demo;
    if (mToneRevision != mAudioTicket.revision) {
        mToneRevision = mAudioTicket.revision; mSilentZone = false;
    }
    if (!systemAudioAllowed()) {
        mPlayFile = 0;
        mWavData = nullptr;
        mWavLen = mWavPos = 0;
        idleStream();
        lock.unlock();
        usleep(100000);
        return;
    }
    //reinit sound to prevent hang bug
    //happens ~ every 15 minutes
    if(++mReinitPostscale>18000)
    {
        mReinitPostscale = 0;
        if(!mStreamIdle)
        {
#ifndef Q_OS_WIN
            const int err = snd_pcm_prepare(handle);
            if(err < 0)
            {
                // Same reasoning as resumeStream(): a stream we failed to
                // prepare must not be handed to snd_pcm_drop() later.
                qWarning() << "VarioSound: periodic prepare failed:" << snd_strerror(err);
                mStreamIdle = true;
                if (mDemoTone) mAudioInput.failDemo();
            }
#endif
        }
    }

    if(mPlayFile)
    {
        mPlayFile = 0;
        // Start the pre-loaded alert; it is mixed into the stream from here on.
        auto it = mWavCache.find(mFileToPlay);
        if(it != mWavCache.end() && !it.value().isEmpty()) {
            mWavData = it.value().constData();
            mWavLen  = it.value().size();
            mWavPos  = 0;
        }
    }

    if(!toneAllowed() || (mSilent && !mDemoTone)) {
        // Alerts must still sound on the ground: if one is playing, keep feeding
        // the stream (silence + the mixed-in alert) instead of idling.
        if(mWavData && mWavPos < mWavLen) {
            const int chunk = BUFFER_LEN / 10; // 100 ms
            memset(buffer, 0, chunk * sizeof(int16_t));
            writeAudio(chunk, false, &lock);
            return;
        }
        idleStream();
        lock.unlock();
        usleep(200000);
        return;
    }

    float vSpeedMps = (float)(mDemoTone ? mAudioTicket.cmps : mCmps)/100;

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
        const int frequency = mDemoTone ? mVmf.freq(mVmf.ratio(vSpeedMps,mVmf.itIndex(vSpeedMps)),
                                                   mVmf.itIndex(vSpeedMps)) : mConfigFileComputedFreq;
        generateCompleteBeep(frequency, toneDurationMs, beepCycleMs, &lock);
    }
    else if(mWavData && mWavPos < mWavLen)
    {
        // Silent zone, but an alert is playing: feed silence so it mixes through.
        generateCompleteBeep(0, 0, 100, &lock);
    }
    else
    {
        // Nothing to play: stop the clocks and let the amplifier power down,
        // instead of writing 4800 zero samples every 100 ms for ever.
        idleStream();
        lock.unlock();
        usleep(100000);
    }
}

void VarioSound::run()
{
    while (!mStopRequested.load()) {
        varioSoundTask();
    }
}

void VarioSound::setClimbCmpsOverride(int newClimbCmpsOverride)
{
    QMutexLocker lock(&mStateMutex);
    mClimbCmpsOverride = newClimbCmpsOverride;
}

void VarioSound::setSinkCmpsOverride(int newSinkCmpsOverride)
{
    QMutexLocker lock(&mStateMutex);
    mSinkCmpsOverride = newSinkCmpsOverride;
}

void VarioSound::setSilent(bool silent)
{
    QMutexLocker lock(&mStateMutex);
    mSilent = silent;
}

#ifdef VARIOQT_DESKTOP
void VarioSound::paceDesktopAudio(int samples)
{
    // Pace every PCM, including plug->null. A blocking write/processing already
    // consumes its duration, so sleep only the remainder of this cycle.
    const qint64 remainingUs = samples * 1000000LL / BUFFER_LEN
                               - mDesktopCycleTimer.nsecsElapsed() / 1000;
    if (remainingUs > 0) usleep(static_cast<unsigned long>(remainingUs));
}
#endif

bool VarioSound::systemAudioAllowed() const {
    const auto &session = FlightDataSession::instance();
    return !mStopRequested.load() && (session.allowsFlightSideEffects() || session.isDemo()
        || (session.state() == FlightDataSession::State::LiveWaitingForFreshData
            && !session.replayRestorationPending() && mAudioInput.demoRestorePending()));
}
bool VarioSound::toneAllowed() const {
    if (mStopRequested.load() || !mAudioInput.current(mAudioTicket)) return false;
    const auto &session = FlightDataSession::instance();
    return (mDemoTone && session.isDemo())
        || (!mDemoTone && mAudioTicket.mode == VarioAudioInput::Mode::Live && session.allowsFlightSideEffects()
            && mLiveReplayRevision == session.replayIsolationRevision());
}
bool VarioSound::writeAudio(int samples, bool tone, QMutexLocker *lock) {
    // LIVE keeps its whole-cycle cadence. DEMO is re-admitted every 10 ms;
    // consumed alert samples are limited to admitted chunks, never a discarded cycle.
    const auto &session = FlightDataSession::instance();
    const quint64 replayRevision = session.replayIsolationRevision();
    const int chunkSize = mDemoTone ? BUFFER_LEN/100 : samples;
    int written = 0;
    for (int pos = 0; pos < samples; pos += chunkSize) {
        const int n = qMin(chunkSize,samples-pos);
        discardRetiredReplayAlerts();
        if (mQuiescenceHeld.load() || session.replayIsolationRevision() != replayRevision
                || !(tone ? toneAllowed() : systemAudioAllowed())) break;
        const auto wavData = mWavData;
        const int wavLen = mWavLen, wavPos = mWavPos;
        const auto producer=mAlertProducer;
        const bool flightAlert=mFlightAlert && wavData;
        mixActiveWav(buffer+pos,n);
        lock->unlock();
        resumeStream();
        if (mQuiescenceHeld.load() || mStreamIdle || (flightAlert && !producer.current())
                || session.replayIsolationRevision() != replayRevision
                || !(tone ? toneAllowed() : systemAudioAllowed())) {
            if (mStreamIdle && mDemoTone) mAudioInput.failDemo();
            lock->relock();
            // No samples were submitted: a DEMO revoke must not consume an alert.
            if (!mQuiescenceHeld.load()) { mWavData = wavData; mWavLen = wavLen; mWavPos = wavPos; }
            discardRetiredReplayAlerts();
            break;
        }
#ifdef Q_OS_WIN
        frames = n;
        written += qMax<long>(0, frames);
#else
        frames = snd_pcm_writei(handle,buffer+pos,n);
        if (frames < 0) {
            const auto recovered = snd_pcm_recover(handle,frames,0);
            // A failed DEMO write is not replayed with a now-stale measurement.
            if (mDemoTone) mAudioInput.failDemo();
            if (recovered < 0) qWarning() << "Vario audio write failed:" << snd_strerror(recovered);
        } else if (frames != n) {
            qWarning() << "Vario short write:" << frames << "of" << n;
            if (mDemoTone) mAudioInput.failDemo();
        }
        written += qMax<snd_pcm_sframes_t>(0,frames);
#endif
        lock->relock();
        if (serviceReplayQuiescence(lock) || frames != n) break;
    }
    serviceReplayQuiescence(lock);
    lock->unlock();
#ifdef VARIOQT_DESKTOP
    paceDesktopAudio(written);
#endif
    return written == samples;
}

void VarioSound::discardRetiredReplayAlerts()
{
    // Caller holds mStateMutex. Detect even an entire Replay round-trip that
    // occurred while the audio worker was not scheduled. DEMO leaves this
    // revision unchanged and retains its existing alert/mixing behavior.
    if (mAlertReplayRevision == FlightDataSession::instance().replayIsolationRevision()
            && (!mFlightAlert || mAlertProducer.current())) return;
    mPlayFile = 0; mFileToPlay.clear();
    mWavData = nullptr; mWavLen = mWavPos = 0;
}

void VarioSound::playFlightFile(const QString &filename, FlightWarningToken producer) {
    if (!producer.current() || !systemAudioAllowed()) return;
    QMutexLocker lock(&mStateMutex);
    if (!producer.current() || !systemAudioAllowed()) return;
    mAlertProducer=producer; mFlightAlert=true;
    mAlertReplayRevision=FlightDataSession::instance().replayIsolationRevision();
    mFileToPlay=filename; mPlayFile=1;
}
bool VarioSound::requestReplayQuiescence(quint64 request) {
    QMutexLocker lock(&mStateMutex);
    if (!request || request < mQuiescence.request || mStopRequested.load()) return false;
    const auto generation=FlightDataSession::instance().generation();
    if (request == mQuiescence.request)
        return mQuiescenceHeld.load() && mQuiescence.generation==generation;
    mQuiescenceHeld.store(true);
    mQuiescence.request=request; mQuiescence.generation=generation;
    mQuiescence.state=DropState::Pending; mQuiescence.backendError=0;
    // Retire only commands already present. New-generation submissions during
    // the hold remain queued and are validated on eventual verified release.
    mPlayFile=0; mFileToPlay.clear(); mWavData=nullptr; mWavLen=mWavPos=0;
    mLiveReplayRevision.store(~quint64(0));
    mQuiescence.logicalRetired=true;
    return true;
}
VarioSound::Quiescence VarioSound::replayQuiescence() {
    QMutexLocker lock(&mStateMutex);
    auto q=mQuiescence; q.held=mQuiescenceHeld.load(); return q;
}
bool VarioSound::releaseReplayQuiescence(quint64 request) {
    QMutexLocker lock(&mStateMutex);
    if (!request || request!=mQuiescence.request || !mQuiescenceHeld.load()
            || mQuiescence.state!=DropState::Complete
            || mQuiescence.generation!=FlightDataSession::instance().generation()
            || !FlightDataSession::instance().allowsFlightSideEffects()) return false;
    mQuiescenceHeld.store(false);
    return true;
}
bool VarioSound::serviceReplayQuiescence(QMutexLocker *lock) {
    // Audio-thread only, at points with no PCM call in flight. A racing write
    // may finish before this point; acknowledgement follows its return + drop.
    if (!mQuiescenceHeld.load()) return false;
    if (mQuiescence.state!=DropState::Pending) return true;
    const auto request=mQuiescence.request;
    lock->unlock();
    int error=0;
#ifdef Q_OS_WIN
    error=-ENODEV;
#else
#ifndef VARIOQT_DESKTOP
    if (mPcmClosed) error=0;   // closed while idle: the hardware is already stopped
    else
#endif
    if (!handle) error=-ENODEV;
    else if (mPcmIsFile) error=-ENOTSUP; // file/FIFO flushing cannot attest a drop
    else {
        const auto state=snd_pcm_state(handle);
        if (state==SND_PCM_STATE_OPEN || state==SND_PCM_STATE_DISCONNECTED) error=-ENODEV;
        else error=snd_pcm_drop(handle);
    }
#endif
    mStreamIdle=true;
    lock->relock();
    if (mQuiescence.request==request && mQuiescenceHeld.load()) {
        mQuiescence.backendError=error;
        mQuiescence.state=error<0 ? DropState::Failed : DropState::Complete;
    }
    return true;
}
