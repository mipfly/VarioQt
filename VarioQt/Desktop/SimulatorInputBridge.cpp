#include "SimulatorInputBridge.h"
#include "Hardware/HardwareManager.h"
#include <QFileInfo>
#include <QRegularExpression>
#include <sys/socket.h>
#include <sys/stat.h>
#include <unistd.h>
#include <QApplication>
#include <QWidget>
#include <QEvent>
#include <X11/Xlib.h>
#include <QSocketNotifier>
#include <fcntl.h>
#include <cerrno>

namespace {
volatile sig_atomic_t shutdownWriter = -1;
void requestShutdown(int) {
    const int savedErrno = errno;
    const char byte = 1;
    if (shutdownWriter >= 0) {
        const ssize_t ignored = write(shutdownWriter, &byte, 1);
        (void)ignored;
    }
    errno = savedErrno;
}
}

SimulatorInputBridge::SimulatorInputBridge(QWidget *screen, QObject *parent) : QObject(parent), display(screen) {
    authTimeout.setSingleShot(true);
    connect(&authTimeout, &QTimer::timeout, this, [this] { dropClient(); });
    connect(&server, &QLocalServer::newConnection, this, [this] { acceptClient(); });
}

SimulatorInputBridge::~SimulatorInputBridge() {
    // Disconnect callbacks while every member (especially authTimeout) is
    // still alive; the server owns sockets and is destroyed after the timer.
    dropClient();
    server.close();
    if (qApp) qApp->removeEventFilter(this);
    if (shutdownPipe[0] >= 0) {
        shutdownWriter = -1;
        sigaction(SIGTERM, &previousTerm, nullptr);
        sigaction(SIGINT, &previousInt, nullptr);
        close(shutdownPipe[0]);
        close(shutdownPipe[1]);
    }
}

bool SimulatorInputBridge::startFromEnvironment() {
    const QString path = QString::fromLocal8Bit(qgetenv("VARIOQT_SIM_SOCKET"));
    if (path.isEmpty()) return true;
    token = qgetenv("VARIOQT_SIM_TOKEN");
    bool ok = false;
    ownerPid = qgetenv("VARIOQT_SIM_OWNER_PID").toLongLong(&ok);
    qunsetenv("VARIOQT_SIM_TOKEN");
    struct stat parent;
    const QByteArray directory = QFileInfo(path).absolutePath().toLocal8Bit();
    if (!ok || ownerPid <= 0 ||
        !QRegularExpression("^[0-9a-f]{64}$").match(QString::fromLatin1(token)).hasMatch() ||
        !QFileInfo(path).isAbsolute() ||
        lstat(directory.constData(), &parent) || !S_ISDIR(parent.st_mode) ||
        parent.st_uid != getuid() || (parent.st_mode & 0777) != 0700 ||
        QFileInfo::exists(path)) {
        qCritical("Unsafe simulator endpoint configuration");
        return false;
    }
    server.setMaxPendingConnections(1);
    server.setSocketOptions(QLocalServer::UserAccessOption);
    if (!server.listen(path)) { qCritical("Simulator endpoint listen failed"); return false; }
    // A modal dialog can reject WM_DELETE_WINDOW on the main display. Make
    // process termination an orderly Qt exit, including nested event loops.
    // The signal handler only writes a self-pipe; all Qt work stays on its thread.
    if (pipe2(shutdownPipe, O_CLOEXEC | O_NONBLOCK)) return false;
    shutdownWriter = shutdownPipe[1];
    struct sigaction action = {};
    action.sa_handler = requestShutdown;
    sigemptyset(&action.sa_mask);
    sigaction(SIGTERM, &action, &previousTerm);
    sigaction(SIGINT, &action, &previousInt);
    auto *notifier = new QSocketNotifier(shutdownPipe[0], QSocketNotifier::Read, this);
    connect(notifier, &QSocketNotifier::activated, this, [this, notifier](int) {
        notifier->setEnabled(false);
        dropClient();
        for (auto *pin : pins) if (pin) pin->deassert();
        QCoreApplication::exit(0);
    });
    qApp->installEventFilter(this);
    auto &hw = HardwareManager::instance();
    for (int i = 0; i < 4; ++i) {
        auto *pin = new SysGpio(-1, i + 1, this);
        pins[i] = pin;
        pin->setLongPressTimeout(i == 3 ? 250 : 300, i == 3 ? 50 : 25);
        connect(pin, &SysGpio::gpioDown, &hw, &HardwareManager::gpioDown, Qt::QueuedConnection);
        connect(pin, &SysGpio::gpioPressed, &hw, &HardwareManager::gpioPressed, Qt::QueuedConnection);
        connect(pin, &SysGpio::gpioLongPressed, &hw, &HardwareManager::gpioLongPressed, Qt::QueuedConnection);
        connect(pin, &SysGpio::gpioRepeatPressed, &hw, &HardwareManager::gpioRepeatedPressed, Qt::QueuedConnection);
        connect(pin, &SysGpio::gpioDown, this, [this](int n) { reportEvent("down", n); });
        connect(pin, &SysGpio::gpioPressed, this, [this](int n) { reportEvent("short", n); });
        connect(pin, &SysGpio::gpioLongPressed, this, [this](int n) { reportEvent("long", n); });
        connect(pin, &SysGpio::gpioRepeatPressed, this, [this](int n) { reportEvent("repeat", n); });
        pin->setDirection(SysGpio::PinDirection::Input);
    }
    return true;
}

bool SimulatorInputBridge::eventFilter(QObject *object, QEvent *event) {
    // Hardware dialogs can have independent top-level panels positioned in LCD
    // coordinates. Keep their native windows inside the simulated LCD, without
    // changing QWidget ownership, modality, callbacks or logical coordinates.
    auto *widget = qobject_cast<QWidget *>(object);
    if (event->type() == QEvent::Show && widget && widget != display && widget->isWindow()) {
        Display *x = XOpenDisplay(nullptr);
        if (x) {
            const Window window = widget->winId();
            XUnmapWindow(x, window);
            XSetWindowAttributes attributes = {};
            attributes.override_redirect = True;
            XChangeWindowAttributes(x, window, CWOverrideRedirect, &attributes);
            XReparentWindow(x, window, display->winId(), widget->x(), widget->y());
            XMapWindow(x, window);
            XSync(x, False);
            XCloseDisplay(x);
        }
    }
    return false;
}

void SimulatorInputBridge::acceptClient() {
    while (server.hasPendingConnections()) {
        auto *socket = server.nextPendingConnection();
        struct ucred peer;
        socklen_t size = sizeof(peer);
        if (client || getsockopt(socket->socketDescriptor(), SOL_SOCKET, SO_PEERCRED, &peer, &size) ||
            peer.uid != getuid() || peer.pid != ownerPid) {
            socket->abort(); socket->deleteLater(); continue;
        }
        client = socket;
        client->setReadBufferSize(256);
        authenticated = false;
        connect(client, &QLocalSocket::readyRead, this, [this] { readClient(); });
        connect(client, &QLocalSocket::disconnected, this, [this] { dropClient(); });
        authTimeout.start(2000);
    }
}

void SimulatorInputBridge::dropClient() {
    auto *old = client;
    client = nullptr;
    authenticated = false;
    authTimeout.stop();
    for (auto *pin : pins) if (pin) pin->cancelSimulatorHold();
    if (old) { old->disconnect(this); old->abort(); old->deleteLater(); }
}

void SimulatorInputBridge::readClient() {
    // Bounded line and per-dispatch work; never accumulate an unterminated stream.
    int lines = 0;
    while (client && client->canReadLine() && lines++ < 32) {
        const QByteArray line = client->readLine(82);
        if (line.size() > 80 || !line.endsWith('\n')) { dropClient(); return; }
        if (!authenticated) {
            if (line != "AUTH " + token + "\n") { dropClient(); return; }
            authenticated = true;
            authTimeout.stop();
            client->write("READY\n");
            continue;
        }
        if ((line.size() == 7 && line.startsWith("DOWN ")) ||
            (line.size() == 5 && line.startsWith("UP "))) {
            const int n = line.at(line.size() - 2) - '1';
            if (n >= 0 && n < 4) { pins[n]->setSimulatorPressed(line.startsWith("DOWN")); continue; }
        }
        dropClient(); return;
    }
    if (client && ((client->bytesAvailable() > 80 && !client->canReadLine()) || client->canReadLine())) dropClient();
}

void SimulatorInputBridge::reportEvent(const char *kind, int button) {
    if (authenticated && client) {
        if (client->bytesToWrite() > 4096) { dropClient(); return; }
        client->write(QByteArray("EVENT ") + kind + ' ' + QByteArray::number(button) + '\n');
    }
}
