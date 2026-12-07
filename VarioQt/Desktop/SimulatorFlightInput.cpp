#include "SimulatorFlightInput.h"
#include "Avionics/FlightDataRouter.h"
#include <QFileInfo>
#include <QDebug>
#include <QFile>
#ifndef Q_OS_WIN
#include <sys/stat.h>
#include <unistd.h>
#endif

QString simulatorFlightSocket(const QString &legacySocket) {
    if (legacySocket != "/tmp/MipFlyLoggerServerGPS") return {};
    const QString path = qEnvironmentVariable("VARIOQT_SIM_FLIGHT_SOCKET");
    if (path.isEmpty()) return {};
#ifdef Q_OS_WIN
    if (!path.startsWith(QLatin1String("onex-sim-flight-")) || path.contains('/') || path.contains('\\')) {
        qWarning() << "SIM_FLIGHT_REJECTED unsafe/invalid named pipe" << path;
        return {};
    }
    return path;
#else
    struct stat parent, socket;
    const QByteArray dir = QFile::encodeName(QFileInfo(path).absolutePath());
    const QByteArray name = QFile::encodeName(path);
    if (!QFileInfo(path).isAbsolute() || name.size() > 100
            || ::lstat(dir.constData(), &parent) || !S_ISDIR(parent.st_mode)
            || parent.st_uid != getuid() || (parent.st_mode & 0077)
            || ::lstat(name.constData(), &socket) || !S_ISSOCK(socket.st_mode)
            || socket.st_uid != getuid() || (socket.st_mode & 0077)) {
        qWarning() << "SIM_FLIGHT_REJECTED unsafe/missing private socket" << path;
        return {};
    }
    return path;
#endif
}
