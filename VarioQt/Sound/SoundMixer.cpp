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

#include "SoundMixer.h"
#include <iostream>

SoundMixer::SoundMixer(const char *name)
{
    snd_mixer_open(&mHandle, 0);
    snd_mixer_attach(mHandle, "hw:0");  // Changed from "default" to "hw:0"
    snd_mixer_selem_register(mHandle, NULL, NULL);
    snd_mixer_load(mHandle);
    snd_mixer_selem_id_malloc(&mSid);
    snd_mixer_selem_id_set_index(mSid, 0);
    snd_mixer_selem_id_set_name(mSid, name);
    mElem = snd_mixer_find_selem(mHandle, mSid);

    // Add error check to prevent crash
    if (!mElem) {
        std::cerr << "Error: Mixer element '" << name << "' not found\n";
        mRangeMin = 0;
        mRangeMax = 100;
        return;
    }

    snd_mixer_selem_get_playback_volume_range(mElem, &mRangeMin, &mRangeMax);
}

SoundMixer::~SoundMixer()
{
    if (mHandle) {
        snd_mixer_close(mHandle);
    }
    if (mSid) {
        snd_mixer_selem_id_free(mSid);
    }
}

void SoundMixer::setVolume(int volumePercent)
{
    if (!mElem) return;  // Safety check

    if(volumePercent<0)volumePercent = 0;
    if(volumePercent>100)volumePercent = 100;
    snd_mixer_selem_set_playback_volume_all(mElem, volumePercent * mRangeMax / 100);
}
