#include "WaypointFilePolicy.h"
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSet>
#ifndef Q_OS_WIN
#include <sys/stat.h>
#include <unistd.h>
#include <cerrno>
#endif

namespace {
QString spelling(QString path)
{
    // Conservative Win32/NTFS recognition on case-sensitive hosts too.
    path.replace('\\', '/');
    QStringList parts = path.split('/');
    for (QString &part : parts) {
        if (part == "." || part == "..") continue;
        while (part.endsWith('.') || part.endsWith(' ')) part.chop(1);
    }
    return QDir::cleanPath(parts.join('/')).toCaseFolded();
}
struct Resolution {
    QSet<QString> destinations;
    bool failed = false;
};

Resolution resolve(const QString &path)
{
    Resolution result;
    QString current = "/";
    QStringList pending = path.split('/', Qt::SkipEmptyParts);
    int links = 0;
    while (!pending.isEmpty()) {
        const QString component = pending.takeFirst();
        if (component == ".") continue;
        if (component == "..") {
            const int slash = current.lastIndexOf('/');
            current = slash <= 0 ? QString("/") : current.left(slash);
            continue;
        }
        const QString candidate = current + (current == "/" ? "" : "/") + component;
        // Keep final alias names as well as their referents: the reserved name
        // remains protected even when TAKEOFFS.csv itself is a dangling link.
        if (pending.isEmpty()) result.destinations.insert(spelling(candidate));
        const QByteArray encoded = QFile::encodeName(candidate);
#ifndef Q_OS_WIN
        struct stat info;
        if (::lstat(encoded.constData(), &info) == 0) {
            if (S_ISLNK(info.st_mode)) {
                // Bound cycles and expansion. Read raw text: Qt symLinkTarget
                // cleans a/dir-link/.. before the filesystem can interpret it.
                if (++links >= 32) { result.failed = true; return result; }
                char buffer[4096];
                const ssize_t size = ::readlink(encoded.constData(), buffer, sizeof(buffer));
                if (size <= 0 || size == ssize_t(sizeof(buffer))) { result.failed = true; return result; }
                const QByteArray raw(buffer, int(size));
                const QString link = QFile::decodeName(raw);
                if (QFile::encodeName(link) != raw) { result.failed = true; return result; }
                if (QDir::isAbsolutePath(link)) current = "/";
                pending = link.split('/', Qt::SkipEmptyParts) + pending;
                continue;
            }
        } else if (errno != ENOENT && errno != ENOTDIR) {
            result.failed = true;
            return result;
        }
#else
        Q_UNUSED(encoded);
        Q_UNUSED(links);
#endif
        // Missing final components still have an identity by destination path.
        // Resolve links before later '..', never by a lexical cleanPath first.
        current = candidate;
    }
    result.destinations.insert(spelling(current));
    return result;
}
bool sameFile(const QString &a, const QString &b)
{
#ifdef Q_OS_WIN
    const QString ca = QFileInfo(a).canonicalFilePath();
    const QString cb = QFileInfo(b).canonicalFilePath();
    return !ca.isEmpty() && ca.compare(cb, Qt::CaseInsensitive) == 0;
#else
    struct stat left, right;
    return ::stat(QFile::encodeName(a).constData(), &left) == 0
            && ::stat(QFile::encodeName(b).constData(), &right) == 0
            && left.st_dev == right.st_dev && left.st_ino == right.st_ino;
#endif
}
}

QString WaypointFilePolicy::targetPath(const QString &root, const QString &name)
{
    return QDir::isAbsolutePath(name) ? name : QDir(root).absolutePath() + '/' + name;
}

bool WaypointFilePolicy::isProtectedTarget(const QString &root, const QString &name)
{
    if (root.contains(QChar(0)) || name.contains(QChar(0))) return true;
    const QString target = targetPath(root, name);
    const QString catalogue = targetPath(root, QStringLiteral("TAKEOFFS.csv"));
    if (sameFile(target, catalogue)) return true;
    const Resolution requested = resolve(target);
    if (requested.failed) return true;
    const Resolution reserved = resolve(catalogue);
    // A defective catalogue chain does not globally disable ordinary WPTs.
    // Its discovered final aliases remain reserved; unusable requests fail closed.
    for (const QString &destination : requested.destinations)
        if (reserved.destinations.contains(destination)) return true;
    return false;
}
