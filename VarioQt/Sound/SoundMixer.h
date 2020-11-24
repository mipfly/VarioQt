#ifndef SOUNDMIXER_H
#define SOUNDMIXER_H

#include <alsa/asoundlib.h>
#include <alsa/mixer.h>
#include <QObject>

class SoundMixer
{
public:
    explicit SoundMixer(const char *name);
    ~SoundMixer();

    void setVolume(int volumePercent);

private:
    long int mRangeMin,mRangeMax;
    snd_mixer_selem_id_t *mSid;
    snd_mixer_elem_t *mElem;
    const char *mCard;
    snd_mixer_t *mHandle;
};
#endif // SOUNDMIXER_H
