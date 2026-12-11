#include "OneXLaunchProvenance.h"

#include <QCoreApplication>
#include <QFile>
#include <QRegularExpression>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

namespace {

QByteArray readProcFile(const char *path)
{
    QFile file(QString::fromLatin1(path));
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return file.read(4096);
}

QByteArray processStartTime(const QByteArray &stat)
{
    // comm is enclosed in parentheses and may contain spaces or parentheses.
    const int commEnd = stat.lastIndexOf(')');
    if (commEnd < 0)
        return {};
    const auto fields = stat.mid(commEnd + 1).simplified().split(' ');
    constexpr int startTimeIndex = 22 - 3;
    if (fields.size() <= startTimeIndex)
        return {};
    const auto startTime = fields.at(startTimeIndex);
    bool valid = false;
    const auto ticks = startTime.toULongLong(&valid);
    return valid && ticks > 0 && QByteArray::number(ticks) == startTime ? startTime : QByteArray();
}

QByteArray readMarker(const char *path)
{
    const int fd = ::open(path, O_RDONLY | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK);
    if (fd < 0)
        return {};
    struct stat status;
    char data[128];
    ssize_t size = -1;
    if (::fstat(fd, &status) == 0 && S_ISREG(status.st_mode)
            && (status.st_mode & 07777) == 0600 && status.st_uid == ::geteuid()) {
        size = ::read(fd, data, sizeof(data));
    }
    ::close(fd);
    if (size <= 0 || size >= ssize_t(sizeof(data)))
        return {};
    return QByteArray(data, int(size));
}

OneX::LaunchProvenance resolveLaunchProvenance(const QStringList &arguments, const char *markerPath)
{
    using OneX::LaunchProvenance;
    if (arguments.mid(1).count(QStringLiteral("--onex-initial-boot-launch")) != 1)
        return LaunchProvenance::Unknown;

    const auto marker = readMarker(markerPath);
    if (marker.isEmpty())
        return LaunchProvenance::Unknown;

    auto bootId = readProcFile("/proc/sys/kernel/random/boot_id");
    if (bootId.endsWith('\n'))
        bootId.chop(1);
    const QRegularExpression uuid(QStringLiteral("\\A[0-9a-f]{8}(-[0-9a-f]{4}){3}-[0-9a-f]{12}\\z"));
    if (!uuid.match(QString::fromLatin1(bootId)).hasMatch())
        return LaunchProvenance::Unknown;

    const auto startTime = processStartTime(readProcFile("/proc/self/stat"));
    if (startTime.isEmpty())
        return LaunchProvenance::Unknown;
    const auto expected = bootId + ' ' + QByteArray::number(::getpid()) + ' ' + startTime + '\n';
    return marker == expected ? LaunchProvenance::InitialBootLaunch : LaunchProvenance::Unknown;
}

} // namespace

OneX::LaunchProvenance OneX::launchProvenance()
{
    static const auto provenance = resolveLaunchProvenance(QCoreApplication::arguments(),
                                                           "/run/varioqt.initial-launch");
    return provenance;
}
