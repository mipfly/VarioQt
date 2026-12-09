#ifndef DEMOUIHOST_H
#define DEMOUIHOST_H
#include "Hardware/ButtonInputTrace.h"
#include <QString>
#include <functional>

// Passive, header-only seam between the shared main window and the DEMO
// presentation controller. The OneX target never creates a host (the platform
// policy returns none); the Desktop target creates it over the existing service.
class DemoUiHost {
public:
    enum class Event { Down, Short, Long, Released };
    struct Hooks {
        std::function<bool()> canEnter, shutdownRequested;
        std::function<void(int)> navigate;
        std::function<void(const QString &)> changed;
        std::function<void(const QString &)> returned; // empty = ordinary exit
    };
    virtual ~DemoUiHost() = default;
    // Reads the platform's recorded-flight setting, launches and reports failure itself.
    virtual bool launchFromSettings(int upButton) = 0;
    virtual bool button(int button, Event event) = 0;
    virtual bool active() const = 0;
    virtual unsigned heldButtons() const = 0;
    virtual void place() = 0;
#ifdef VARIOQT_INPUT_TRACE
    virtual ButtonInputTrace::Context inputTraceContext() const = 0;
#endif
};
#endif
