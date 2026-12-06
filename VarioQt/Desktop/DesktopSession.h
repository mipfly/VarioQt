#ifndef DESKTOPSESSION_H
#define DESKTOPSESSION_H
#if !defined(VARIOQT_DESKTOP) || defined(__arm__) || defined(__aarch64__)
#error DesktopSession requires the native Desktop build
#endif

#include <QString>
#include <QStringList>

struct DesktopSessionConfig {
    int version = 1;
    QString flightSourceType = QStringLiteral("none"); // "raw", "igc", "none"
    QString flightSourcePath;
    qint64 startLine = 0;
    double preferredSpeed = 1.0;

    QString uiProfile = QStringLiteral("testrbw.xml");
    QString panel = QStringLiteral("rbw"); // "rbw", "mono"
    bool landscape = false;
    bool darkTheme = false;
    QString displayRenderMode = QStringLiteral("st7306"); // "st7306", "rgb"

    QString mbtilesPath;
    QString hgtDir;
    QString airspacePath;
    QString waypointsPath;
    QString taskPath;
};

struct DesktopValidationReport {
    bool ok = false;
    QStringList errors;
    QStringList warnings;
};

class DesktopSession {
public:
    static DesktopSessionConfig currentFromRuntime(const QStringList &cliArgs);
    static DesktopValidationReport validate(const DesktopSessionConfig &cfg);

    static bool saveToFile(const QString &filePath, const DesktopSessionConfig &cfg, QString &errorOut);
    static bool loadFromFile(const QString &filePath, DesktopSessionConfig &cfgOut, QString &errorOut);

    static QString lastValidSessionFile();
    static bool saveLastValid(const DesktopSessionConfig &cfg);
    static bool loadLastValid(DesktopSessionConfig &cfgOut, QString &errorOut);

    static bool applyToRuntime(const DesktopSessionConfig &cfg, const DesktopSessionConfig &prevCfg,
                               bool &needsRestartOut, QString &errorOut, bool liveReload = true);
    static QStringList buildCliArgsForSession(const DesktopSessionConfig &cfg);
    static bool validateUiXml(const QString &path, bool &landscapeOut, bool &hasDeviceOut, QString &errorOut);
};

#endif // DESKTOPSESSION_H
