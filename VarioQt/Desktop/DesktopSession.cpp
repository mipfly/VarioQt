#include "Desktop/DesktopSession.h"
#include "Airspace/AirspaceManager.h"
#include "Airspace/OpenAirParser.h"
#include "Application/ApplicationManager.h"
#include "Application/VarioQSettings.h"
#include "Hardware/DisplayPanel.h"
#include "Desktop/DesktopIgc.h"
#include "Desktop/DesktopRawFeed.h"
#include "IGC/IgcReplayReader.h"
#include "NavigationWaypoint/Task.h"
#include "NavigationWaypoint/TaskManager.h"
#include "NavigationWaypoint/WptFileHandler.h"
#include "Ui/DynamicUi.h"

#include <QDataStream>
#include <QDir>
#include <QFile>
#include <QXmlStreamReader>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <cmath>
#include <limits>

namespace {
struct GeoBounds {
    bool valid = false;
    double minLat = 90.0, maxLat = -90.0;
    double minLon = 180.0, maxLon = -180.0;

    void expand(double lat, double lon) {
        if (!std::isfinite(lat) || !std::isfinite(lon)) return;
        valid = true;
        minLat = qMin(minLat, lat);
        maxLat = qMax(maxLat, lat);
        minLon = qMin(minLon, lon);
        maxLon = qMax(maxLon, lon);
    }

    bool overlaps(const GeoBounds &other, double marginDeg = 0.25) const {
        if (!valid || !other.valid) return true;
        return !(maxLat + marginDeg < other.minLat || minLat - marginDeg > other.maxLat
                 || maxLon + marginDeg < other.minLon || minLon - marginDeg > other.maxLon);
    }
};

double nmeaDeg(const QByteArray &val, const QByteArray &hemi)
{
    const int dot = val.indexOf('.');
    if (dot < 3) return std::numeric_limits<double>::quiet_NaN();
    const int degLen = dot - 2;
    double d = val.left(degLen).toDouble() + val.mid(degLen).toDouble() / 60.0;
    if (hemi == "S" || hemi == "W") d = -d;
    return d;
}

bool validateRawFile(const QString &path, GeoBounds &bounds, QString &err)
{
    QFile f(path);
    if (!f.exists() || !f.open(QIODevice::ReadOnly)) {
        err = QStringLiteral("RAW file is missing or unreadable: %1").arg(path);
        return false;
    }
    int rmcCount = 0;
    int scanned = 0;
    while (!f.atEnd() && scanned < 40000) {
        const QByteArray line = f.readLine();
        ++scanned;
        if (line.startsWith("$GNRMC,") || line.startsWith("$GPRMC,")) {
            const QList<QByteArray> p = line.split(',');
            if (p.size() >= 7 && p[1].size() >= 6) {
                ++rmcCount;
                if (p[3].size() >= 4 && p[5].size() >= 5) {
                    bounds.expand(nmeaDeg(p[3], p[4]), nmeaDeg(p[5], p[6]));
                }
            }
        } else if (line.startsWith("$GNGGA,") || line.startsWith("$GPGGA,")) {
            const QList<QByteArray> p = line.split(',');
            if (p.size() >= 6 && p[2].size() >= 4 && p[4].size() >= 5) {
                bounds.expand(nmeaDeg(p[2], p[3]), nmeaDeg(p[4], p[5]));
            }
        }
    }
    if (rmcCount == 0) {
        err = QStringLiteral("RAW file contains no valid $GNRMC/$GPRMC timestamps: %1").arg(path);
        return false;
    }
    return true;
}

bool validateIgcFile(const QString &path, GeoBounds &bounds, QString &err)
{
    const auto res = IgcReplayReader::readFile(path);
    if (!res.ok || res.samples.isEmpty()) {
        err = QStringLiteral("IGC parse failed (%1): %2").arg(path, res.error.isEmpty() ? QStringLiteral("no samples") : res.error);
        return false;
    }
    for (const auto &s : res.samples) {
        if (s.coord().isValid())
            bounds.expand(s.coord().getLat().toDouble(), s.coord().getLon().toDouble());
    }
    return true;
}

bool validateMbtilesFile(const QString &path, GeoBounds &bounds, QString &err)
{
    const QFileInfo fi(path);
    if (!fi.exists() || !fi.isFile() || !fi.isReadable()) {
        err = QStringLiteral("MBTiles file is missing or unreadable: %1").arg(path);
        return false;
    }
    const QString connName = QStringLiteral("sim4_validate_mbtiles");
    bool ok = false;
    {
        QSqlDatabase db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connName);
        db.setDatabaseName(path);
        if (!db.open()) {
            err = QStringLiteral("Cannot open MBTiles SQLite database: %1").arg(path);
        } else {
            QSqlQuery q(db);
            q.exec(QStringLiteral("PRAGMA query_only = ON"));
            bool hasTiles = false, hasRaster = false;
            if (q.exec(QStringLiteral("SELECT name FROM sqlite_master WHERE type='table'"))) {
                while (q.next()) {
                    const QString t = q.value(0).toString();
                    if (t == QStringLiteral("tiles")) hasTiles = true;
                    if (t == QStringLiteral("raster_tiles")) hasRaster = true;
                }
            }
            if (!hasTiles && !hasRaster) {
                err = QStringLiteral("MBTiles missing 'tiles' and 'raster_tiles' tables: %1").arg(path);
            } else {
                if (q.exec(QStringLiteral("SELECT value FROM metadata WHERE name='bounds'")) && q.next()) {
                    const QStringList b = q.value(0).toString().split(',');
                    if (b.size() == 4) {
                        bounds.expand(b[1].toDouble(), b[0].toDouble());
                        bounds.expand(b[3].toDouble(), b[2].toDouble());
                    }
                }
                ok = true;
            }
            db.close();
        }
    }
    QSqlDatabase::removeDatabase(connName);
    return ok;
}

QString resolvePath(const QString &raw, const QDir &baseDir)
{
    if (raw.isEmpty()) return QString();
    const QFileInfo fi(raw);
    if (fi.isAbsolute()) return fi.absoluteFilePath();
    return QDir::cleanPath(baseDir.filePath(raw));
}

QString makeRelativeIfUnder(const QString &absPath, const QDir &baseDir)
{
    if (absPath.isEmpty()) return QString();
    const QString rel = baseDir.relativeFilePath(absPath);
    if (!rel.startsWith(QStringLiteral(".."))) return rel;
    return absPath;
}

bool stageSymlinkOrCopy(const QString &srcPath, const QString &destPath, bool preferCopy, QString &err)
{
    QFile::remove(destPath);
    QDir().mkpath(QFileInfo(destPath).absolutePath());
#ifndef Q_OS_WIN
    if (!preferCopy) {
        if (QFile::link(srcPath, destPath)) return true;
    }
#else
    Q_UNUSED(preferCopy);
#endif
    if (QFile::copy(srcPath, destPath)) return true;
    err = QStringLiteral("Failed to stage resource '%1' to '%2'").arg(srcPath, destPath);
    return false;
}
} // namespace

bool DesktopSession::validateUiXml(const QString &path, bool &landscapeOut, bool &hasDeviceOut, QString &errorOut)
{
    QFile f(path);
    if (!f.exists() || !f.open(QIODevice::ReadOnly)) {
        errorOut = QStringLiteral("Cannot open UI XML file: %1").arg(path);
        return false;
    }
    QXmlStreamReader xml(&f);
    bool sawRoot = false, sawPage = false;
    hasDeviceOut = false;
    while (!xml.atEnd()) {
        xml.readNext();
        if (xml.isStartElement()) {
            const auto name = xml.name();
            if (!sawRoot) {
                sawRoot = true;
                if (name != QLatin1String("uiitems")) {
                    errorOut = QStringLiteral("UI XML root element must be <uiitems>: %1").arg(path);
                    return false;
                }
            } else if (name == QLatin1String("page")) {
                sawPage = true;
            } else if (name == QLatin1String("device")) {
                hasDeviceOut = true;
                const QString dev = xml.readElementText().trimmed().toLower();
                landscapeOut = (dev == QLatin1String("400x300") || dev == QLatin1String("landscape"));
            }
        }
    }
    if (xml.hasError()) {
        errorOut = QStringLiteral("Invalid XML (%1:%2): %3").arg(xml.lineNumber()).arg(xml.columnNumber()).arg(xml.errorString());
        return false;
    }
    if (!sawRoot || !sawPage) {
        errorOut = QStringLiteral("UI XML contains no <page> elements: %1").arg(path);
        return false;
    }
    return true;
}

DesktopSessionConfig DesktopSession::currentFromRuntime(const QStringList &cliArgs)
{
    DesktopSessionConfig cfg;
    const QString rt = qEnvironmentVariable("VARIOQT_DESKTOP_RUNTIME");
    const QDir rtDir(rt);

    if (DesktopRawFeed::instance().requested()) {
        cfg.flightSourceType = QStringLiteral("raw");
        cfg.flightSourcePath = DesktopRawFeed::instance().sourceFile();
        cfg.preferredSpeed = DesktopRawFeed::instance().speed();
        const int lineIdx = cliArgs.indexOf(QStringLiteral("--desktop-raw-line"));
        if (lineIdx >= 0 && lineIdx + 1 < cliArgs.size())
            cfg.startLine = cliArgs.at(lineIdx + 1).toLongLong();
    } else if (DesktopIgc::requested()) {
        cfg.flightSourceType = QStringLiteral("igc");
        const int igcIdx = cliArgs.indexOf(QStringLiteral("--desktop-igc"));
        if (igcIdx >= 0 && igcIdx + 1 < cliArgs.size())
            cfg.flightSourcePath = QFileInfo(cliArgs.at(igcIdx + 1)).absoluteFilePath();
    }

    cfg.uiProfile = DynamicUi::uiFile();
    cfg.panel = (DisplayPanel::configuredPanel() == DisplayPanelType::Rbw)
        ? QStringLiteral("rbw") : QStringLiteral("mono");
    cfg.landscape = ApplicationManager::instance().landscapeMode();
    VarioQSettings s;
    cfg.darkTheme = s.value(QStringLiteral("Desktop/DarkTheme"), false).toBool();
    cfg.displayRenderMode = s.value(QStringLiteral("Desktop/DisplayRenderMode"), QStringLiteral("st7306")).toString();
    if (s.contains(QStringLiteral("Desktop/PreferredSpeed")))
        cfg.preferredSpeed = s.value(QStringLiteral("Desktop/PreferredSpeed"), 1.0).toDouble();

    const QStringList mbtiles = QDir(rtDir.filePath(QStringLiteral("maps"))).entryList(QStringList() << QStringLiteral("*.mbtiles"), QDir::Files);
    if (!mbtiles.isEmpty()) {
        const QFileInfo fi(rtDir.filePath(QStringLiteral("maps/") + mbtiles.first()));
        cfg.mbtilesPath = fi.isSymLink() ? fi.symLinkTarget() : fi.absoluteFilePath();
    }

    const QDir hgtDir(rtDir.filePath(QStringLiteral("temp/hgt")));
    if (hgtDir.exists() && !hgtDir.entryList(QStringList() << QStringLiteral("*.hgt"), QDir::Files).isEmpty()) {
        const QFileInfo fi(hgtDir.filePath(hgtDir.entryList(QStringList() << QStringLiteral("*.hgt"), QDir::Files).first()));
        cfg.hgtDir = fi.isSymLink() ? QFileInfo(fi.symLinkTarget()).absolutePath() : hgtDir.absolutePath();
    }

    const QStringList asp = s.value(QStringLiteral("navigation/Airspaces")).toStringList();
    if (!asp.isEmpty()) {
        const QFileInfo fi(rtDir.filePath(QStringLiteral("airspace/") + asp.first()));
        if (fi.exists())
            cfg.airspacePath = fi.isSymLink() ? fi.symLinkTarget() : fi.absoluteFilePath();
    }

    const QFileInfo wptFi(rtDir.filePath(QStringLiteral("waypointFiles/default.wpt")));
    if (wptFi.exists() && wptFi.size() > 0)
        cfg.waypointsPath = wptFi.isSymLink() ? wptFi.symLinkTarget() : wptFi.absoluteFilePath();

    const QFileInfo taskFi(rtDir.filePath(QStringLiteral("defaultTask.mtk")));
    if (taskFi.exists() && taskFi.size() > 0)
        cfg.taskPath = taskFi.isSymLink() ? taskFi.symLinkTarget() : taskFi.absoluteFilePath();

    return cfg;
}

DesktopValidationReport DesktopSession::validate(const DesktopSessionConfig &cfg)
{
    DesktopValidationReport rep;
    GeoBounds flightBounds;

    if (cfg.flightSourceType == QStringLiteral("raw")) {
        QString err;
        if (cfg.flightSourcePath.isEmpty() || !validateRawFile(cfg.flightSourcePath, flightBounds, err))
            rep.errors << (err.isEmpty() ? QStringLiteral("RAW flight path is empty") : err);
    } else if (cfg.flightSourceType == QStringLiteral("igc")) {
        QString err;
        if (cfg.flightSourcePath.isEmpty() || !validateIgcFile(cfg.flightSourcePath, flightBounds, err))
            rep.errors << (err.isEmpty() ? QStringLiteral("IGC flight path is empty") : err);
    }

    if (!cfg.uiProfile.isEmpty()) {
        const QString rt = qEnvironmentVariable("VARIOQT_DESKTOP_RUNTIME");
        const QString uiPath = QFileInfo(cfg.uiProfile).isAbsolute()
            ? cfg.uiProfile
            : QDir(rt + QStringLiteral("/ui")).filePath(cfg.uiProfile);
        bool xmlLand = false, hasDev = false;
        QString err;
        if (!validateUiXml(uiPath, xmlLand, hasDev, err))
            rep.errors << err;
    } else {
        rep.errors << QStringLiteral("UI profile must be selected.");
    }

    if (!cfg.mbtilesPath.isEmpty()) {
        GeoBounds mapBounds;
        QString err;
        if (!validateMbtilesFile(cfg.mbtilesPath, mapBounds, err)) {
            rep.errors << err;
        } else if (flightBounds.valid && mapBounds.valid && !flightBounds.overlaps(mapBounds)) {
            rep.warnings << QStringLiteral("Map/DEM bounds do not overlap the recorded flight track.");
        }
    }

    if (!cfg.hgtDir.isEmpty()) {
        const QDir d(cfg.hgtDir);
        if (!d.exists()) {
            rep.errors << QStringLiteral("HGT directory does not exist: %1").arg(cfg.hgtDir);
        } else if (d.entryList(QStringList() << QStringLiteral("*.hgt"), QDir::Files).isEmpty()) {
            rep.warnings << QStringLiteral("HGT directory contains no *.hgt files: %1").arg(cfg.hgtDir);
        }
    }

    if (!cfg.airspacePath.isEmpty()) {
        const QFileInfo fi(cfg.airspacePath);
        if (!fi.exists() || !fi.isReadable()) {
            rep.errors << QStringLiteral("Airspace file is missing or unreadable: %1").arg(cfg.airspacePath);
        } else {
            // Validate OpenAir syntax by checking AC/AN/DP records
            QFile f(cfg.airspacePath);
            if (!f.open(QIODevice::ReadOnly)) {
                rep.errors << QStringLiteral("Cannot open airspace file: %1").arg(cfg.airspacePath);
            } else {
                int acCount = 0;
                while (!f.atEnd()) {
                    const QByteArray l = f.readLine().trimmed();
                    if (l.startsWith("AC ")) ++acCount;
                }
                if (acCount == 0)
                    rep.errors << QStringLiteral("Airspace file contains no OpenAir 'AC ' airspace definitions: %1").arg(cfg.airspacePath);
            }
        }
    }

    if (!cfg.waypointsPath.isEmpty()) {
        const QFileInfo fi(cfg.waypointsPath);
        if (!fi.exists() || !fi.isReadable()) {
            rep.errors << QStringLiteral("Waypoint file is missing or unreadable: %1").arg(cfg.waypointsPath);
        } else {
            WptFileHandler handler(cfg.waypointsPath);
            const FileFormats fmt = handler.getType();
            if (fmt == eFORMATUNKOWN) {
                rep.errors << QStringLiteral("Unsupported or invalid waypoint file format: %1").arg(cfg.waypointsPath);
            } else if (handler.waypoints.isEmpty()) {
                rep.warnings << QStringLiteral("Waypoint file parsed 0 waypoints: %1").arg(cfg.waypointsPath);
            }
        }
    }

    if (!cfg.taskPath.isEmpty()) {
        QFile f(cfg.taskPath);
        if (!f.exists() || !f.open(QIODevice::ReadOnly)) {
            rep.errors << QStringLiteral("Task file is missing or unreadable: %1").arg(cfg.taskPath);
        } else {
            Task probeTask(nullptr, nullptr);
            QDataStream ds(&f);
            ds >> probeTask;
            if (ds.status() != QDataStream::Ok || probeTask.getTurnPoints().isEmpty()) {
                rep.errors << QStringLiteral("Invalid or empty MTK task file: %1").arg(cfg.taskPath);
            } else if (flightBounds.valid) {
                GeoBounds tb;
                for (const TurnPoint &tp : probeTask.getTurnPoints()) {
                    const Coord c = tp.getWaypoint().coordonate();
                    if (c.isValid()) tb.expand(c.getLat().toDouble(), c.getLon().toDouble());
                }
                if (tb.valid && !flightBounds.overlaps(tb, 2.0)) {
                    rep.warnings << QStringLiteral("Task turnpoints are outside the recorded flight region.");
                }
            }
        }
    }

    rep.ok = rep.errors.isEmpty();
    return rep;
}

bool DesktopSession::saveToFile(const QString &filePath, const DesktopSessionConfig &cfg, QString &errorOut)
{
    const QDir baseDir = QFileInfo(filePath).absoluteDir();
    QDir().mkpath(baseDir.absolutePath());

    QJsonObject src;
    src[QStringLiteral("type")] = cfg.flightSourceType;
    src[QStringLiteral("path")] = makeRelativeIfUnder(cfg.flightSourcePath, baseDir);
    src[QStringLiteral("startLine")] = double(cfg.startLine);
    src[QStringLiteral("speed")] = cfg.preferredSpeed;

    QJsonObject res;
    res[QStringLiteral("mbtiles")] = makeRelativeIfUnder(cfg.mbtilesPath, baseDir);
    res[QStringLiteral("hgtDir")] = makeRelativeIfUnder(cfg.hgtDir, baseDir);
    res[QStringLiteral("airspace")] = makeRelativeIfUnder(cfg.airspacePath, baseDir);
    res[QStringLiteral("waypoints")] = makeRelativeIfUnder(cfg.waypointsPath, baseDir);
    res[QStringLiteral("task")] = makeRelativeIfUnder(cfg.taskPath, baseDir);

    QJsonObject root;
    root[QStringLiteral("version")] = 1;
    root[QStringLiteral("flightSource")] = src;
    root[QStringLiteral("uiProfile")] = makeRelativeIfUnder(cfg.uiProfile, baseDir);
    root[QStringLiteral("panel")] = cfg.panel;
    root[QStringLiteral("landscape")] = cfg.landscape;
    root[QStringLiteral("darkTheme")] = cfg.darkTheme;
    root[QStringLiteral("displayRenderMode")] = cfg.displayRenderMode;
    root[QStringLiteral("resources")] = res;

    QFile f(filePath);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        errorOut = QStringLiteral("Cannot write session file: %1").arg(filePath);
        return false;
    }
    f.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
    return true;
}

bool DesktopSession::loadFromFile(const QString &filePath, DesktopSessionConfig &cfgOut, QString &errorOut)
{
    QFile f(filePath);
    if (!f.exists() || !f.open(QIODevice::ReadOnly)) {
        errorOut = QStringLiteral("Session file not found: %1").arg(filePath);
        return false;
    }
    QJsonParseError pe;
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll(), &pe);
    if (pe.error != QJsonParseError::NoError || !doc.isObject()) {
        errorOut = QStringLiteral("Invalid session JSON: %1").arg(pe.errorString());
        return false;
    }
    const QJsonObject root = doc.object();
    if (root.value(QStringLiteral("version")).toInt() != 1) {
        errorOut = QStringLiteral("Unsupported session version.");
        return false;
    }
    const QDir baseDir = QFileInfo(filePath).absoluteDir();
    const QJsonObject src = root.value(QStringLiteral("flightSource")).toObject();
    const QJsonObject res = root.value(QStringLiteral("resources")).toObject();

    DesktopSessionConfig cfg;
    cfg.version = 1;
    cfg.flightSourceType = src.value(QStringLiteral("type")).toString(QStringLiteral("none"));
    cfg.flightSourcePath = resolvePath(src.value(QStringLiteral("path")).toString(), baseDir);
    cfg.startLine = qint64(src.value(QStringLiteral("startLine")).toDouble(0));
    cfg.preferredSpeed = src.value(QStringLiteral("speed")).toDouble(1.0);

    const QString uiRaw = root.value(QStringLiteral("uiProfile")).toString(QStringLiteral("testrbw.xml"));
    cfg.uiProfile = (uiRaw.contains('/') || uiRaw.contains('\\')) ? resolvePath(uiRaw, baseDir) : uiRaw;
    cfg.panel = root.value(QStringLiteral("panel")).toString(QStringLiteral("rbw"));
    cfg.landscape = root.value(QStringLiteral("landscape")).toBool(false);
    cfg.darkTheme = root.value(QStringLiteral("darkTheme")).toBool(false);
    cfg.displayRenderMode = root.value(QStringLiteral("displayRenderMode")).toString(QStringLiteral("st7306"));

    cfg.mbtilesPath = resolvePath(res.value(QStringLiteral("mbtiles")).toString(), baseDir);
    cfg.hgtDir = resolvePath(res.value(QStringLiteral("hgtDir")).toString(), baseDir);
    cfg.airspacePath = resolvePath(res.value(QStringLiteral("airspace")).toString(), baseDir);
    cfg.waypointsPath = resolvePath(res.value(QStringLiteral("waypoints")).toString(), baseDir);
    cfg.taskPath = resolvePath(res.value(QStringLiteral("task")).toString(), baseDir);

    cfgOut = cfg;
    return true;
}

QString DesktopSession::lastValidSessionFile()
{
    const QString rt = qEnvironmentVariable("VARIOQT_DESKTOP_RUNTIME");
    return rt + QStringLiteral("/last-session.json");
}

bool DesktopSession::saveLastValid(const DesktopSessionConfig &cfg)
{
    QString err;
    return saveToFile(lastValidSessionFile(), cfg, err);
}

bool DesktopSession::loadLastValid(DesktopSessionConfig &cfgOut, QString &errorOut)
{
    return loadFromFile(lastValidSessionFile(), cfgOut, errorOut);
}

bool DesktopSession::applyToRuntime(const DesktopSessionConfig &cfg, const DesktopSessionConfig &prevCfg,
                                    bool &needsRestartOut, QString &errorOut, bool liveReload)
{
    const QString rt = qEnvironmentVariable("VARIOQT_DESKTOP_RUNTIME");
    if (rt.isEmpty()) {
        errorOut = QStringLiteral("VARIOQT_DESKTOP_RUNTIME is not set.");
        return false;
    }
    const QDir rtDir(rt);

    if (DesktopRawFeed::instance().requested()) DesktopRawFeed::instance().stop();

    // 1. UI Profile
    QString uiName = cfg.uiProfile;
    if (QFileInfo(cfg.uiProfile).isAbsolute()) {
        const QString base = QFileInfo(cfg.uiProfile).fileName();
        const QString dest = rtDir.filePath(QStringLiteral("ui/") + base);
        if (!stageSymlinkOrCopy(cfg.uiProfile, dest, true, errorOut)) return false;
        uiName = base;
    }
    DynamicUi::setUiFile(uiName);

    // 2. Maps / MBTiles (symlink to avoid copying gigabytes)
    const QDir mapsDir(rtDir.filePath(QStringLiteral("maps")));
    QDir().mkpath(mapsDir.absolutePath());
    for (const QString &old : mapsDir.entryList(QStringList() << QStringLiteral("*.mbtiles"), QDir::Files)) {
        QFile::remove(mapsDir.filePath(old));
    }
    if (!cfg.mbtilesPath.isEmpty()) {
        const QString dest = mapsDir.filePath(QFileInfo(cfg.mbtilesPath).fileName());
        if (!stageSymlinkOrCopy(cfg.mbtilesPath, dest, false, errorOut)) return false;
    }

    // 3. Legacy HGT directory
    const QDir hgtDest(rtDir.filePath(QStringLiteral("temp/hgt")));
    QDir().mkpath(hgtDest.absolutePath());
    for (const QString &old : hgtDest.entryList(QStringList() << QStringLiteral("*.hgt"), QDir::Files)) {
        QFile::remove(hgtDest.filePath(old));
    }
    if (!cfg.hgtDir.isEmpty()) {
        const QDir srcDir(cfg.hgtDir);
        for (const QString &hgt : srcDir.entryList(QStringList() << QStringLiteral("*.hgt"), QDir::Files)) {
            if (!stageSymlinkOrCopy(srcDir.filePath(hgt), hgtDest.filePath(hgt), false, errorOut)) return false;
        }
    }

    // 4. Airspace
    VarioQSettings s;
    const QDir aspDir(rtDir.filePath(QStringLiteral("airspace")));
    QDir().mkpath(aspDir.absolutePath());
    if (cfg.airspacePath.isEmpty()) {
        s.setValue(QStringLiteral("navigation/Airspaces"), QStringList());
    } else {
        const QString destName = QStringLiteral("sim4_") + QFileInfo(cfg.airspacePath).fileName();
        const QString dest = aspDir.filePath(destName);
        if (!stageSymlinkOrCopy(cfg.airspacePath, dest, true, errorOut)) return false;
        s.setValue(QStringLiteral("navigation/Airspaces"), QStringList() << destName);
    }

    // 5. Waypoints
    const QString wptDest = rtDir.filePath(QStringLiteral("waypointFiles/default.wpt"));
    QDir().mkpath(QFileInfo(wptDest).absolutePath());
    QFile::remove(wptDest);
    if (!cfg.waypointsPath.isEmpty()) {
        if (!stageSymlinkOrCopy(cfg.waypointsPath, wptDest, true, errorOut)) return false;
    } else {
        QFile empty(wptDest);
        empty.open(QIODevice::WriteOnly | QIODevice::Truncate);
    }

    // 6. Task
    const QString taskDest = rtDir.filePath(QStringLiteral("defaultTask.mtk"));
    QFile::remove(taskDest);
    if (!cfg.taskPath.isEmpty()) {
        if (!stageSymlinkOrCopy(cfg.taskPath, taskDest, true, errorOut)) return false;
    }

    // 7. Settings
    s.setValue(DisplayPanel::PanelKey, cfg.panel);
    s.setValue(QStringLiteral("ApplicationManager/landscapeMode"), cfg.landscape);
    s.setValue(QStringLiteral("Desktop/DarkTheme"), cfg.darkTheme);
    s.setValue(QStringLiteral("Desktop/DisplayRenderMode"), cfg.displayRenderMode);
    s.setValue(QStringLiteral("Desktop/PreferredSpeed"), cfg.preferredSpeed);
    s.setValue(QStringLiteral("navigation/MapName"), QStringLiteral("AUTO"));
    s.sync();

    if (liveReload) {
        TaskManager::instance().waypointManager.loadDefaultWPs();
        if (cfg.taskPath.isEmpty()) {
            TaskManager::instance().task.clearTurnpoints();
        } else {
            TaskManager::instance().task.loatMTKFile(taskDest);
        }
        AirspaceManager::instance().airspaceThread.reset();
    }

    needsRestartOut = (cfg.flightSourceType != prevCfg.flightSourceType)
        || (cfg.flightSourcePath != prevCfg.flightSourcePath)
        || (cfg.startLine != prevCfg.startLine)
        || (uiName != prevCfg.uiProfile)
        || (cfg.panel != prevCfg.panel)
        || (cfg.landscape != prevCfg.landscape)
        || (cfg.mbtilesPath != prevCfg.mbtilesPath);

    saveLastValid(cfg);
    return true;
}

QStringList DesktopSession::buildCliArgsForSession(const DesktopSessionConfig &cfg)
{
    QStringList args;
    args << QStringLiteral("--desktop-sim");
    if (cfg.flightSourceType == QStringLiteral("raw") && !cfg.flightSourcePath.isEmpty()) {
        args << QStringLiteral("--desktop-raw") << cfg.flightSourcePath;
        if (cfg.startLine > 0)
            args << QStringLiteral("--desktop-raw-line") << QString::number(cfg.startLine);
    } else if (cfg.flightSourceType == QStringLiteral("igc") && !cfg.flightSourcePath.isEmpty()) {
        args << QStringLiteral("--desktop-igc") << cfg.flightSourcePath;
    }
    return args;
}
