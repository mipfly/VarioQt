#pragma once
#if !defined(VARIOQT_DESKTOP_SIMULATOR) || !defined(VARIOQT_DESKTOP) || !defined(__x86_64__) || defined(__ARMEL__)
#error "SimulatorInputBridge is exclusive to the native simulator build"
#endif
#include <QObject>
#include <QLocalServer>
#include <QLocalSocket>
#include <QTimer>
#include "Hardware/SysGpio.h"
#include <signal.h>
class QWidget;

// One authenticated, same-process-owner client. Protocol: AUTH <64 hex>, then
// DOWN [1-4] / UP [1-4], LF terminated, <=80 bytes per line. No other controls.
class SimulatorInputBridge : public QObject {
public:
    explicit SimulatorInputBridge(QWidget *display, QObject *parent = nullptr);
    ~SimulatorInputBridge() override;
    bool startFromEnvironment();
private:
    QWidget *display;
    int shutdownPipe[2] = {-1, -1};
    struct sigaction previousTerm = {}, previousInt = {};
    bool eventFilter(QObject *object, QEvent *event) override;
    QLocalServer server;
    QLocalSocket *client = nullptr;
    QTimer authTimeout;
    QByteArray token;
    bool authenticated = false;
    qint64 ownerPid = 0;
    SysGpio *pins[4] = {};
    void acceptClient();
    void readClient();
    void dropClient();
    void reportEvent(const char *kind, int button);
};
