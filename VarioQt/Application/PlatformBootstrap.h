#ifndef VARIOQT_PLATFORM_BOOTSTRAP_H
#define VARIOQT_PLATFORM_BOOTSTRAP_H

#include <QStringList>
#include <memory>

class QApplication;
class mainui;

// One implementation is selected by qmake. These hooks preserve the existing
// ordering around the shared application, singleton graph and mainui lifetime.
class PlatformBootstrap
{
public:
    static bool validateRuntime();
    PlatformBootstrap();
    ~PlatformBootstrap();

    bool configure(const QStringList &arguments);
    void initializeApplication();
    void initializeSettings();
    bool liveXcEnabled() const;
    void prepareWindow(const QStringList &arguments);
    void configureWindow(mainui &window);
    int exec(QApplication &application, mainui &window);

private:
    // Desktop QSettings must outlive mainui, as in the original main().
    struct State;
    std::unique_ptr<State> mState;
};

#endif
