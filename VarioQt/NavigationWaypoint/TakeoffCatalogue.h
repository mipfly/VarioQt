#ifndef TAKEOFFCATALOGUE_H
#define TAKEOFFCATALOGUE_H

#include <QIODevice>
#include <QString>
#include <QVector>
#include "NavigationUtils/Coord.h"

// Owned, read-only snapshot. No navigation, settings, logging or reload side effects.
class TakeoffCatalogue
{
public:
    enum class Status { Uninitialized, Missing, Unreadable, Invalid, Empty, Usable };
    enum class Issue {
        None, InvalidPath, InspectionFailed, NotRegularFile, OpenFailed,
        FileChanged, ReadFailed, FileLimit, LineLimit, RecordLimit,
        Encoding, ControlCharacter, Header, Csv, Name, Coordinate
    };
    enum Limits {
        MaxFileBytes = 1024 * 1024, MaxLineBytes = 2048, MaxRecords = 10000,
        MaxNameBytes = 128, MaxNameScalars = 64
    };
    struct Entry {
        QString name;
        Coord coordinate;
        int sourceLine = 0; // One-based physical line, including the header.
    };
    struct Diagnostic {
        Issue issue = Issue::None;
        int line = 0; // Zero for filesystem/device errors without a source line.
        int records = 0; // Valid records preceding failure (not exposed as entries).
    };

    static QString fileName();
    // Linux/POSIX adapter: no final symlinks, special files or write access.
    static TakeoffCatalogue loadFile(const QString &path);
    // Already-open binary device, positioned at the start of a finite stream.
    // Consumes the stream; never opens/closes, seeks or writes the caller's device.
    static TakeoffCatalogue parse(QIODevice &device);

    Status status() const { return mStatus; }
    const Diagnostic &diagnostic() const { return mDiagnostic; }
    const QVector<Entry> &entries() const { return mEntries; }

private:
    Status mStatus = Status::Uninitialized;
    Diagnostic mDiagnostic;
    QVector<Entry> mEntries;
    static TakeoffCatalogue failure(Status status, Issue issue, int line = 0,
                                    int records = 0);
    static Issue appendLine(QByteArray line, int number, QVector<Entry> &entries);
};

#endif
