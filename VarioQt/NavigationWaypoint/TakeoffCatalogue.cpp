#include "TakeoffCatalogue.h"

#include <QFile>
#include <cmath>
#include <cerrno>
#ifndef Q_OS_WIN
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#else
#include <QFileInfo>
#endif
#include <utility>

namespace {
// Validate before QString conversion: reject overlong sequences, surrogates,
// truncated sequences and values outside the Unicode scalar range.
bool strictUtf8(const QByteArray &bytes)
{
    for (int i = 0; i < bytes.size();) {
        const unsigned char first = static_cast<unsigned char>(bytes.at(i++));
        if (first < 0x80) continue;
        int remaining;
        uint scalar;
        uint minimum;
        if (first >= 0xc2 && first <= 0xdf) {
            remaining = 1; scalar = first & 0x1f; minimum = 0x80;
        } else if (first >= 0xe0 && first <= 0xef) {
            remaining = 2; scalar = first & 0x0f; minimum = 0x800;
        } else if (first >= 0xf0 && first <= 0xf4) {
            remaining = 3; scalar = first & 7; minimum = 0x10000;
        } else return false;
        if (bytes.size() - i < remaining) return false;
        while (remaining--) {
            const unsigned char next = static_cast<unsigned char>(bytes.at(i++));
            if ((next & 0xc0) != 0x80) return false;
            scalar = (scalar << 6) | (next & 0x3f);
        }
        if (scalar < minimum || scalar > 0x10ffff ||
            (scalar >= 0xd800 && scalar <= 0xdfff)) return false;
    }
    return true;
}

bool coordinate(QString token, double limit, double &value)
{
    // Only ASCII space/tab may surround a numeric token.
    int begin = 0, end = token.size();
    while (begin < end && (token.at(begin) == ' ' || token.at(begin) == '\t')) ++begin;
    while (end > begin && (token.at(end - 1) == ' ' || token.at(end - 1) == '\t')) --end;
    token = token.mid(begin, end - begin);
    int i = 0;
    if (i < token.size() && (token.at(i) == '+' || token.at(i) == '-')) ++i;
    const int integerStart = i;
    while (i < token.size() && token.at(i) >= '0' && token.at(i) <= '9') ++i;
    if (i == integerStart) return false;
    if (i < token.size() && token.at(i) == '.') {
        const int fractionStart = ++i;
        while (i < token.size() && token.at(i) >= '0' && token.at(i) <= '9') ++i;
        if (i == fractionStart || i - fractionStart > 12) return false;
    }
    if (i != token.size()) return false;
    bool ok = false;
    value = token.toDouble(&ok); // QString conversion is C-locale, independent of UI locale.
    return ok && std::isfinite(value) && value >= -limit && value <= limit;
}
}

QString TakeoffCatalogue::fileName()
{
    return QStringLiteral("TAKEOFFS.csv");
}

TakeoffCatalogue TakeoffCatalogue::failure(Status status, Issue issue, int line, int records)
{
    TakeoffCatalogue result;
    result.mStatus = status;
    result.mDiagnostic.issue = issue;
    result.mDiagnostic.line = line;
    result.mDiagnostic.records = records;
    return result; // Never publish partially parsed entries.
}

TakeoffCatalogue::Issue TakeoffCatalogue::appendLine(QByteArray bytes, int number,
                                                    QVector<Entry> &entries)
{
    if (number == 1 && bytes.startsWith("\xef\xbb\xbf")) bytes.remove(0, 3);
    if (!strictUtf8(bytes)) return Issue::Encoding;
    // Qt may consume a leading BOM during decoding; only the one removed above is legal.
    if (bytes.contains("\xef\xbb\xbf")) return Issue::ControlCharacter;
    // Explicit length retains embedded NUL so validation cannot lose a suffix.
    const QString line = QString::fromUtf8(bytes.constData(), bytes.size());
    for (uint scalar : line.toUcs4()) {
        const QChar::Category category = QChar::category(scalar);
        if (scalar == 0xfeff || (category == QChar::Other_Control && scalar != '\t') ||
            category == QChar::Separator_Line || category == QChar::Separator_Paragraph)
            return Issue::ControlCharacter;
    }
    if (number == 1)
        return bytes == "name,latitude,longitude" ? Issue::None : Issue::Header;
    if (line.trimmed().isEmpty()) return Issue::None;
    if (entries.size() == MaxRecords) return Issue::RecordLimit;

    QString name;
    int i = 0;
    if (line.at(0) == '"') {
        ++i;
        bool closed = false;
        while (i < line.size()) {
            const QChar c = line.at(i++);
            if (c != '"') name += c;
            else if (i < line.size() && line.at(i) == '"') { name += '"'; ++i; }
            else { closed = true; break; }
        }
        if (!closed || i == line.size() || line.at(i) != ',') return Issue::Csv;
    } else {
        while (i < line.size() && line.at(i) != ',') {
            if (line.at(i) == '"') return Issue::Csv;
            name += line.at(i++);
        }
        if (i == line.size()) return Issue::Csv;
    }
    const int secondComma = line.indexOf(',', i + 1);
    if (secondComma < 0 || line.indexOf(',', secondComma + 1) >= 0) return Issue::Csv;
    name = name.trimmed();
    const QVector<uint> scalars = name.toUcs4();
    if (name.toUtf8().size() > MaxNameBytes || scalars.size() > MaxNameScalars)
        return Issue::Name;
    bool named = false;
    for (uint scalar : scalars) {
        if (QChar::category(scalar) == QChar::Other_Control) return Issue::Name;
        named = named || QChar::isLetterOrNumber(scalar);
    }
    if (!named) return Issue::Name;
    double latitude = 0, longitude = 0;
    if (!coordinate(line.mid(i + 1, secondComma - i - 1), 90, latitude) ||
        !coordinate(line.mid(secondComma + 1), 180, longitude)) return Issue::Coordinate;
    Entry entry;
    entry.name = name;
    entry.coordinate.setLat(latitude);
    entry.coordinate.setLon(longitude);
    entry.sourceLine = number;
    entries.append(entry);
    return Issue::None;
}

TakeoffCatalogue TakeoffCatalogue::parse(QIODevice &device)
{
    if (!device.isOpen() || !device.isReadable() || device.isTextModeEnabled())
        return failure(Status::Unreadable, Issue::ReadFailed);
    QVector<Entry> entries;
    QByteArray line;
    int lineNumber = 1;
    qint64 consumed = 0;
    char chunk[4096];
    for (;;) {
        // One extra byte detects oversized streams, including changing/sequential devices.
        const qint64 count = device.read(chunk, qMin<qint64>(sizeof chunk, MaxFileBytes - consumed + 1));
        if (count < 0 || (count == 0 && !device.atEnd()))
            return failure(Status::Unreadable, Issue::ReadFailed, lineNumber, entries.size());
        if (count == 0) break;
        consumed += count;
        if (consumed > MaxFileBytes)
            return failure(Status::Invalid, Issue::FileLimit, lineNumber, entries.size());
        for (qint64 i = 0; i < count; ++i) {
            const char c = chunk[i];
            if (c == '\n') {
                if (line.endsWith('\r')) line.chop(1);
                const Issue issue = appendLine(line, lineNumber, entries);
                if (issue != Issue::None)
                    return failure(Status::Invalid, issue, lineNumber, entries.size());
                line.clear();
                ++lineNumber;
            } else {
                // At most one extra byte for the CR of CRLF; never an unbounded readLine.
                if (line.size() == MaxLineBytes + 1 ||
                    (line.size() == MaxLineBytes && c != '\r'))
                    return failure(Status::Invalid, Issue::LineLimit, lineNumber, entries.size());
                line += c;
            }
        }
    }
    if (!line.isEmpty()) {
        if (line.endsWith('\r'))
            return failure(Status::Invalid, Issue::ControlCharacter, lineNumber, entries.size());
        const Issue issue = appendLine(line, lineNumber, entries);
        if (issue != Issue::None) return failure(Status::Invalid, issue, lineNumber, entries.size());
    }
    TakeoffCatalogue result;
    result.mStatus = entries.isEmpty() ? Status::Empty : Status::Usable;
    result.mDiagnostic.records = entries.size();
    result.mEntries = std::move(entries);
    return result;
}

TakeoffCatalogue TakeoffCatalogue::loadFile(const QString &path)
{
    if (path.isEmpty() || path.contains(QChar(0)))
        return failure(Status::Unreadable, Issue::InvalidPath);
#ifdef Q_OS_WIN
    const QFileInfo fi(path);
    if (!fi.exists()) return failure(Status::Missing, Issue::InspectionFailed);
    if (fi.isSymLink() || !fi.isFile()) return failure(Status::Invalid, Issue::NotRegularFile);
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) return failure(Status::Unreadable, Issue::OpenFailed);
    return parse(file);
#else
    const QByteArray nativePath = QFile::encodeName(path);
    struct stat inspected;
    if (::lstat(nativePath.constData(), &inspected) != 0)
        return failure(errno == ENOENT ? Status::Missing : Status::Unreadable,
                       Issue::InspectionFailed);
    if (!S_ISREG(inspected.st_mode)) return failure(Status::Invalid, Issue::NotRegularFile);
    int fd;
    do {
        fd = ::open(nativePath.constData(), O_RDONLY | O_NONBLOCK | O_CLOEXEC | O_NOFOLLOW);
    } while (fd < 0 && errno == EINTR);
    if (fd < 0) return failure(Status::Unreadable, Issue::OpenFailed);
    struct stat opened;
    if (::fstat(fd, &opened) != 0) {
        ::close(fd);
        return failure(Status::Unreadable, Issue::InspectionFailed);
    }
    if (!S_ISREG(opened.st_mode)) {
        ::close(fd);
        return failure(Status::Invalid, Issue::NotRegularFile);
    }
    if (inspected.st_dev != opened.st_dev || inspected.st_ino != opened.st_ino) {
        ::close(fd);
        return failure(Status::Unreadable, Issue::FileChanged);
    }
    QFile file;
    if (!file.open(fd, QIODevice::ReadOnly, QFileDevice::AutoCloseHandle)) {
        ::close(fd);
        return failure(Status::Unreadable, Issue::OpenFailed);
    }
    return parse(file);
#endif
}
