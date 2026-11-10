#ifndef VARIOAUDIOINPUT_H
#define VARIOAUDIOINPUT_H
#include "Demo/DemoAudioState.h"
#include <atomic>
#include <mutex>

// One current measurement, not a queue of tones. The adapter owns publication;
// the audio worker owns rendering. No mutex is held across PCM operations.
class VarioAudioInput {
public:
    enum class Mode { Live, Blocked, Demo };
    struct Snapshot {
        Mode mode = Mode::Live;
        quint64 revision = 1;
        int cmps = 0;
        DemoAudioState identity;
    };
    Snapshot snapshot() const;
    bool publishDemo(const DemoAudioState &sample, int cmps);
    void invalidateDemo();
    void freshLive();
    void replayBoundary();
    void failDemo();
    void shutdown();
    bool current(const Snapshot &ticket) const;
    bool demoRestorePending() const { return mDemoRestore.load(); }
    void setDemoVolume(int percent);
    float demoVolume() const { return mDemoVolume.load()/100.0f; }
private:
    mutable std::mutex mMutex;
    Snapshot mValue;
    std::atomic<quint64> mRevision{1};
    std::atomic<bool> mDemoRestore{false}, mFailed{false}, mShutdown{false};
    std::atomic<int> mDemoVolume{20};
};
#endif
