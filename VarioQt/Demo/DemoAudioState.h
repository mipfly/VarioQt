#ifndef DEMOAUDIOSTATE_H
#define DEMOAUDIOSTATE_H
#include "RawDemoPlayer.h"
#include "Avionics/FlightAcquisition.h"
struct DemoAudioState {
    FlightSourceToken source;
    RawDemoPlayer::Context context;
    quint64 recordIndex = 0;
    double verticalSpeedMps = 0;
    bool eligible = false;
};
#endif
