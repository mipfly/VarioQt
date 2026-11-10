#ifndef DEMOAUDIOADAPTER_H
#define DEMOAUDIOADAPTER_H
#include "VarioAudioInput.h"
#include "Demo/DemoService.h"

class DemoAudioAdapter : public QObject {
public:
    DemoAudioAdapter(DemoService &service, FlightDataRouter &router, VarioAudioInput &input);
    ~DemoAudioAdapter();
    bool bound() const { return mBound; }
    bool receive(const DemoAudioState &sample); // also revalidates delayed test deliveries
    void invalidate();
    void shutdown();
private:
    QPointer<DemoService> mService;
    QPointer<FlightDataRouter> mRouter;
    VarioAudioInput &mInput;
    bool mBound = false, mRetired = false, mOwnedDemo = false;
};
#endif
