# Shared by build/onex-app.pri and the tail of VarioQt.pro / VarioQt_Release.pro.
# Also inspect caller-supplied inputs; shared IGC/FlightAnalytics remain legitimate.
VARIOQT_INPUT_VARIABLES = SOURCES HEADERS FORMS RESOURCES
for(input, VARIOQT_INPUT_VARIABLES) {
    for(path, $$input) {
        contains(path, ".*(Desktop/|UnitTests/|Doc/DocShooter).*"): error("OneX input list contains host/test code")
        # LIVE-only: active DEMO/Replay components exist in the Desktop target only
        # (build/simulation.pri). Passive DemoFlightHistory/DemoAudioState and the IGC reader stay shared.
        contains(path, "(.*/)?Demo/(RawDemoPlayer|RawDemoRecord|RawDemoDecoder|DemoPresentation|DemoService|DemoUiController|DemoIndicator).*"): error("OneX input list contains active DEMO code")
        contains(path, "(.*/)?(Replay/(IgcFrameAdapter|ReplayEligibility|ReplayClock|PlaybackScheduler)|Application/ReplayService|DataSources/(LocalReplay|RawWebReplay)|Sound/DemoAudioAdapter).*"): error("OneX input list contains active Replay/simulation code")
        contains(path, "(.*/)?Platforms/OneX/OneXReplayServicePolicy.*"): error("OneX input list contains the retired Replay service policy")
    }
}
