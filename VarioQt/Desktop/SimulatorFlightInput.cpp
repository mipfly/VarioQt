#include "SimulatorFlightInput.h"
#include "Avionics/FlightDataRouter.h"
#include <QFileInfo>
#include <QDebug>
#include <QFile>
#include <sys/stat.h>
#include <unistd.h>

QString simulatorFlightSocket(const QString &legacySocket) {
    if (legacySocket != "/tmp/MipFlyLoggerServerGPS") return {};
    const QString path = qEnvironmentVariable("VARIOQT_SIM_FLIGHT_SOCKET");
    if (path.isEmpty()) return {};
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
}
