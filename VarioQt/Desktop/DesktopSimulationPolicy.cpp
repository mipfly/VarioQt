#include "Application/SimulationPolicy.h"
#if defined(__arm__) || defined(__aarch64__)
#error Desktop simulation policy cannot be compiled in the ARM target
#endif
#include "Application/VarioQSettings.h"
#include "Demo/DemoIndicator.h"
#include "Demo/DemoService.h"
#include "Demo/DemoUiController.h"
#include "Sound/DemoAudioAdapter.h"
#include "Ui/Warning.h"
#include "Utils/PowerOffManager.h"
#include <QCoreApplication>
#include <QDebug>
#include <memory>

namespace {
// Owns the DEMO overlay and the controller exactly as the shared main window
// used to: indicator first, controller second, both children of the window.
class DesktopDemoUi final : public DemoUiHost {
public:
    DesktopDemoUi(QWidget *window, Hooks hooks) : mIndicator(new DemoIndicator(window)) {
        const auto changed = hooks.changed;
        hooks.changed = [this, changed](const QString &text) {
            mIndicator->setCounter(text);
            if (changed) changed(text);
        };
        const auto returned = hooks.returned;
        hooks.returned = [returned](const QString &error) {
            if (returned) returned(error);
            if (!error.isEmpty() && PowerOffManager::instance().intent() == PowerOffManager::Intent::None)
                Warning::showWarning(QCoreApplication::translate("mainui", "DEMO"), error, 5);
        };
        mController.reset(new DemoUiController(DemoService::instance(), std::move(hooks), window));
    }
    bool launchFromSettings(int upButton) override {
        VarioQSettings settings;
        const QString path = settings.value("Demo/RawLogPath", QStringLiteral("/mnt/mipfly/demo/raw.log")).toString();
        if (mController->launch(path, upButton)) return true;
        Warning::showWarning(QCoreApplication::translate("mainui", "DEMO"),
            QCoreApplication::translate("mainui", "Unavailable: flight, recording, source, shutdown or recording path"), 5);
        return false;
    }
    bool button(int button, Event event) override { return mController->button(button, event); }
    bool active() const override { return mController->active(); }
    unsigned heldButtons() const override { return mController->heldButtons(); }
    void place() override { mIndicator->place(); }
#ifdef VARIOQT_INPUT_TRACE
    ButtonInputTrace::Context inputTraceContext() const override { return mController->inputTraceContext(); }
#endif
private:
    DemoIndicator *mIndicator;
    std::unique_ptr<DemoUiController> mController;
};
}

void SimulationPolicy::replayActionRequested()
{
    Warning::showWarning(QCoreApplication::translate("FlightsMenu", "Replay"),
                         QCoreApplication::translate("FlightsMenu", "Replay not available yet"), 3);
}
DemoUiHost *SimulationPolicy::createDemoUi(QWidget *window, DemoUiHost::Hooks hooks)
{
    return new DesktopDemoUi(window, std::move(hooks));
}
QObject *SimulationPolicy::createDemoAudio(FlightDataRouter &router, VarioAudioInput &input)
{
    auto *adapter = new DemoAudioAdapter(DemoService::instance(), router, input);
    if (!adapter->bound()) qWarning() << "DEMO audio binding unavailable; DEMO tones remain inhibited";
    return adapter;
}
