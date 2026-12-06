#include "Desktop/DesktopIgc.h"
#include "Desktop/DesktopSimClock.h"
#include "mainui.h"
#include "Application/ReplayService.h"
#include "Application/VarioQSettings.h"
#include "Avionics/AircraftManager.h"
#include "Avionics/WindManager.h"
#include "Avionics/VarioAverageManager.h"
#include "Avionics/GroundSpeedAverage.h"
#include "Avionics/GlideManager.h"
#include "Avionics/ThermalMap.h"
#include "Ui/Navi.h"
#include "NavigationWaypoint/TaskManager.h"
#include <QApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QDialog>
#include <QVBoxLayout>
#include <QPushButton>
#include <QLabel>
#include <QComboBox>
#include <QSignalBlocker>
#include <QDebug>
namespace {
QString fixture, output;
bool configured=false, enabled=false, validation=false;
int duration=300, repeats=2;
QList<int> capturePages{1};
ReplayService *owner=nullptr;
QString argument(const QStringList &args, const QString &key) {
    const int i=args.indexOf(key); return i>=0 && i+1<args.size() ? args.at(i+1) : QString();
}
}
bool DesktopIgc::configure(const QStringList &args) {
    if (configured) return false;
    configured=true;
    if (!args.contains("--desktop-igc")) return true;
    fixture=QFileInfo(argument(args,"--desktop-igc")).canonicalFilePath();
    QFile input(fixture);
    if (fixture.isEmpty() || !input.open(QIODevice::ReadOnly)) return false;
    const auto hash=QCryptographicHash::hash(input.readAll(),QCryptographicHash::Sha256).toHex();
    const bool allowed=(QFileInfo(fixture).fileName()=="2026-06-28-XCT-VAR-09.igc"
        && hash=="72cd9057691733e1e60cd41fc00bca2afbfeb7f7336c35ffb155e876a5b3328a")
        || (QFileInfo(fixture).fileName()=="2026-09-26-NO-LOCATION-1.IGC"
        && hash=="5835c03abcd8e4df8068023f0826b8c1e40e241c0b0926d1961c8167e0614c50");
    if (!allowed) { qCritical("Desktop IGC fixture identity rejected"); return false; }
    validation=args.contains("--desktop-validate");
    const QString seconds=argument(args,"--desktop-duration");
    if (!seconds.isEmpty()) { bool ok=false;duration=seconds.toInt(&ok);if (!ok || duration<10 || duration>900) return false; }
    const QString repeat=argument(args,"--desktop-repeat");
    if (!repeat.isEmpty()) { bool ok=false; repeats=repeat.toInt(&ok);if (!ok || repeats<1 || repeats>3) return false; }
    const QString pages=argument(args,"--desktop-capture-pages");
    if (!pages.isEmpty()) {
        capturePages.clear();
        for (const auto &page:pages.split(',')) { bool ok=false;int n=page.toInt(&ok);if (!ok || n<1 || n>99) return false;capturePages.append(n); }
    }
    output=argument(args,"--desktop-evidence");
    if (output.isEmpty()) output=QDir::current().filePath("replay-evidence");
    if (!QDir().mkpath(output)) return false;
    enabled=true;return true;
}
bool DesktopIgc::requested() { return enabled; }
bool DesktopIgc::isValidationMode() { return validation; }
bool DesktopIgc::entryAllowed() {
    return enabled && owner && owner->entryIntentValid()
        && !FlightDataSession::instance().recordingRequested();
}
DesktopIgc::DesktopIgc(mainui &window,QObject *parent, bool showToolDialog) : QObject(parent),mWindow(window),
    mService(new ReplayService(FlightDataRouter::instance(),SourceTransitionCoordinator::instance(),
        ReplayService::Capability::DesktopDevelopment,this)),mControls(new QDialog(&window,Qt::Tool)),mStatus(new QLabel(mControls)),mSpeed(new QComboBox(mControls)) {
    owner=mService;
    mControls->setObjectName("desktop-igc-controls");
    mControls->setWindowTitle("Desktop IGC (silent)");
    auto *layout=new QVBoxLayout(mControls);layout->addWidget(mStatus);
    mSpeed->setObjectName("playback-speed");
    mSpeed->addItem(QString::fromUtf8("1× — normal"),1);
    mSpeed->addItem(QString::fromUtf8("5×"),5);
    mSpeed->addItem(QString::fromUtf8("10×"),10);
    layout->addWidget(mSpeed);
    connect(mSpeed,QOverload<int>::of(&QComboBox::currentIndexChanged),this,[this](int index) {
        if (!mService->setDesktopRate(mSpeed->itemData(index).toInt())) {
            const QSignalBlocker guard(mSpeed);
            mSpeed->setCurrentIndex(mSpeed->findData(mService->rate()));
        }
    });
    const auto button=[&](const QString &text,std::function<void()> action) {
        auto *b=new QPushButton(text,mControls);b->setObjectName(text);if (text=="Play 1x") b->setText("Play");layout->addWidget(b);connect(b,&QPushButton::clicked,this,action);
    };
    button("Load / Reload",[this] { load(); });
    button("Play 1x",[this] { mService->play(); });
    button("Pause",[this] { mService->pause(); });
    button("Resume",[this] { mService->resume(); });
    button("Stop",[this] { mService->stop(); });
    auto *path=new QLabel(fixture,mControls);path->setWordWrap(true);layout->addWidget(path);
    mControls->move(window.frameGeometry().right()+20,window.frameGeometry().top());
    if (showToolDialog) mControls->show();
    connect(&mPoll,&QTimer::timeout,this,[this] { poll(); });mPoll.start(200);
    connect(qApp,&QCoreApplication::aboutToQuit,this,[this] { mService->shutdown(); });
    if (!fixture.isEmpty()) load();
}
DesktopIgc::~DesktopIgc() { mService->shutdown();owner=nullptr;delete mControls; }
bool DesktopIgc::loadFile(const QString &path) {
    const QString canonical = QFileInfo(path).canonicalFilePath();
    if (canonical.isEmpty()) return false;
    fixture = canonical;
    return load();
}
void DesktopIgc::play() { mService->play(); }
void DesktopIgc::pause() { mService->pause(); }
void DesktopIgc::resume() { mService->resume(); }
void DesktopIgc::stop() { mService->stop(); }
bool DesktopIgc::setRate(int rate) { return mService->setDesktopRate(rate); }
int DesktopIgc::rate() const { return mService->rate(); }
int DesktopIgc::serviceState() const { return int(mService->state()); }
qint64 DesktopIgc::committedTimeMs() const { return mService->committedTimeMs(); }
int DesktopIgc::committedCount() const { return mService->committedCount(); }
QString DesktopIgc::currentFile() const { return fixture; }
QJsonObject DesktopIgc::modelState() const {
    auto &router=FlightDataRouter::instance();auto &manager=AircraftManager::instance();auto &aircraft=manager.aircraft;
    auto &wind=WindManager::instance();auto &avg=VarioAverageManager::instance();auto &glide=GlideManager::instance();
    QJsonObject r;
    r["source_ms"]=router.transitionToken().origin==FlightSourceOrigin::Replay ? double(router.nowMs()) : -1;
    const auto state=aircraft.primaryCompatibilityState();
    r["observation_id"]=double(state.lastCommit.observationId);
    r["commit_id"]=double(state.lastCommit.commitId);
    r["vario_provenance"]=int(state.rawVerticalSpeed.data.provenance());
    r["vario_altitude_basis"]=int(state.rawVerticalSpeed.stamp.interval.verticalSpeedBasis);
    r["vario_altitude_reference"]=int(state.rawVerticalSpeed.stamp.interval.verticalSpeedReference);
    r["position_provenance"]=int(state.position.data.provenance());
    r["source_origin"]=int(router.transitionToken().origin);r["generation"]=double(router.transitionToken().generation);

    r["track_valid"]=aircraft.available(FlightDataRouter::Field::Course);r["track_deg"]=aircraft.course().toDegrees();
    r["gps_alt_valid"]=aircraft.available(FlightDataRouter::Field::GpsAltitude);r["gps_alt_m"]=aircraft.gpsHeight().toMeters();
    r["speed_valid"]=aircraft.available(FlightDataRouter::Field::GroundSpeed);r["speed_mps"]=aircraft.speed().value();
    r["vario_valid"]=aircraft.available(FlightDataRouter::Field::VerticalSpeed);r["vario_mps"]=aircraft.verticalSpeed().value();
    r["avg_valid"]=avg.available();r["avg_mps"]=avg.average().value();r["glide_valid"]=glide.available();r["glide"]=double(glide.glide());
    r["wind_readings"]=wind.numReadings();r["wind_rms_limit"]=wind.getRmsError();r["wind_spread_limit"]=wind.dataSpread();
    r["wind_valid"]=wind.available();r["wind_from_deg"]=wind.windDir().toDegrees();r["wind_mps"]=wind.windSpeed().value();
    r["lift_valid"]=manager.lastLift.available();r["trail_points"]=manager.flightTrail.trail().size();
    r["thermal_cells"]=ThermalMap::instance().cells().size();r["thermal_raw"]=ThermalMap::instance().rawSamples().size();
    r["recording_requested"]=FlightDataSession::instance().recordingRequested();r["live_effects_allowed"]=router.liveSideEffectsAllowed();
    return r;
}
bool DesktopIgc::load() {
    if (fixture.isEmpty()) return false;
    QFile input(fixture);
    if (!input.open(QIODevice::ReadOnly) || input.size()>4*1024*1024) return false;
    const auto hash=QCryptographicHash::hash(input.readAll(),QCryptographicHash::Sha256).toHex();
    if (hash!="72cd9057691733e1e60cd41fc00bca2afbfeb7f7336c35ffb155e876a5b3328a"
            && hash!="5835c03abcd8e4df8068023f0826b8c1e40e241c0b0926d1961c8167e0614c50") return false;
    return mService->load(fixture);
}
void DesktopIgc::saveState(const QString &label) {
    QJsonObject r=modelState();r["label"]=label;r["cycle"]=mCycle;r["fixture"]=fixture;
    r["service_state"]=int(mService->state());r["service_error"]=int(mService->error());r["detail"]=mService->detail();
    r["rate"]=mService->rate();r["committed"]=mService->committedCount();
    r["layout"]=DynamicUi::uiFile();
    QJsonArray navis;
    for (auto *n:mWindow.findChildren<Navi*>()) if (n->isVisible()) {
        auto s=n->snapshot();QJsonObject v;v["size"]=n->width();v["wspd_enabled"]=n->showWindSpeed();v["track"]=s.track;v["track_valid"]=s.trackValid;
        v["wind_valid"]=s.windFromValid;v["wind_from"]=s.windFrom;v["wind_speed_valid"]=s.windSpeedValid;v["wind_speed_mps"]=s.windSpeedMps;v["wind_text"]=n->diagnostics().windSpeedText;
        v["optimized_valid"]=s.optimizedWaypointValid;v["optimized_bearing"]=s.optimizedWaypoint;v["source_generation"]=double(s.sourceGeneration);
        v["waypoint_valid"]=s.rawWaypointValid;v["waypoint"]=s.rawWaypoint;v["lift_valid"]=s.lastLiftValid;v["font_available"]=n->diagnostics().fontAvailable;navis.append(v);
    }
    r["navi"]=navis;mEvidence.append(r);
    QFile file(QDir(output).filePath("states.json"));if(file.open(QIODevice::WriteOnly)) file.write(QJsonDocument(mEvidence).toJson());
}
void DesktopIgc::poll() {
    static const char *states[]={"No data","Loading","Ready (no observations yet)","Entering","Playing","Paused","Ended","Stopping","Waiting (invalid)","Error"};
    mStatus->setText(QString("%1 — %2x\nSource: %3 ms / %4 observations\n%5")
        .arg(states[int(mService->state())]).arg(mService->rate()).arg(mService->committedTimeMs()).arg(mService->committedCount()).arg(mService->detail()));
    const auto current=mService->state();
    if (current==ReplayService::State::Playing || current==ReplayService::State::Paused) {
        const qint64 srcMs = mService->committedTimeMs();
        const QDateTime utc = FlightDataRouter::instance().sourceUtc();
        if (utc.isValid() && srcMs >= 0) {
            const qint64 delta = DesktopSimClock::instance().isActive()
                ? qMax<qint64>(0, srcMs - DesktopSimClock::instance().recordingElapsedMs())
                : 0;
            DesktopSimClock::instance().syncFromSource(utc, srcMs, delta);
            DesktopSimClock::instance().setPaused(current == ReplayService::State::Paused);
        }
    } else if (current==ReplayService::State::Idle || current==ReplayService::State::Ready) {
        if (DesktopSimClock::instance().isActive()) DesktopSimClock::instance().reset();
    }
    mSpeed->setEnabled(current==ReplayService::State::Idle || current==ReplayService::State::Loading
        || current==ReplayService::State::Ready || current==ReplayService::State::Playing || current==ReplayService::State::Paused);
    for (auto *button:mControls->findChildren<QPushButton*>()) {
        const auto state=mService->state();const auto name=button->objectName();
        button->setEnabled(name=="Load / Reload" ? (state==ReplayService::State::Idle || state==ReplayService::State::Ready || state==ReplayService::State::Error)
            : name=="Play 1x" ? state==ReplayService::State::Ready
            : name=="Pause" ? state==ReplayService::State::Playing
            : name=="Resume" ? state==ReplayService::State::Paused
            : state!=ReplayService::State::Idle && state!=ReplayService::State::Stopping);
    }
    if (!validation || mFinished || mCapturing) return;
    if (mService->state()==ReplayService::State::Error) { saveState("error");mFinished=true;qApp->exit(3);return; }
    if (mStoppingValidation) { if (mService->state()==ReplayService::State::Idle) verifyStopped();return; }
    if (mService->state()==ReplayService::State::Ready) { saveState("loaded-no-data");mService->play();return; }
    const int thresholds[]={0,30,60,120,180,300,600,900};
    const int end=mCycle ? 10 : duration;
    if (mService->state()==ReplayService::State::Playing && mCheckpoint<8
        && mService->elapsedMs()>=qMin(end,thresholds[mCheckpoint])*1000LL) {
        mCapturing=true;mService->pause();mPausedTime=FlightDataRouter::instance().nowMs();mPausedCount=mService->committedCount();
        mPausedModel=modelState();capture(mCheckpoint,0);
    }
}
void DesktopIgc::capture(int index,int page) {
    mWindow.desktopReplayPages().showPage(capturePages.at(page));
    QTimer::singleShot(650,this,[this,index,page] {
        const QString stem=QString("run%1-t%2-page%3").arg(mCycle).arg(index).arg(capturePages.at(page));
        saveState(stem);
        mWindow.grab().save(QDir(output).filePath(stem+".png"));
        for (auto *n:mWindow.findChildren<Navi*>()) if (n->isVisible())
            n->grab().save(QDir(output).filePath(stem+QString("-navi%1-%2.png").arg(n->width()).arg(n->showWindSpeed()?"wspd":"core")));
        if (page+1<capturePages.size()) { capture(index,page+1);return; }
        const bool stable=FlightDataRouter::instance().nowMs()==mPausedTime
            && mService->committedCount()==mPausedCount && modelState()==mPausedModel;
        saveState(stable ? "pause-stable" : "PAUSE-DRIFT");
        if (!stable) { mFinished=true;qApp->exit(4);return; }
        ++mCheckpoint;mCapturing=false;
        const int end=mCycle ? 10 : duration;
        if (mService->elapsedMs()>=end*1000LL) finish(); else mService->resume();
    });
}
void DesktopIgc::finish() {
    mStoppingValidation=true;mService->stop();
}
void DesktopIgc::verifyStopped() {
    mStoppingValidation=false;mCapturing=true;
    mWindow.desktopReplayPages().showPage(capturePages.first());
    QTimer::singleShot(650,this,[this] {
        const auto state=modelState();
        const bool invalid=FlightDataRouter::instance().desktopNoDataReady()
            && !state["track_valid"].toBool() && !state["gps_alt_valid"].toBool()
            && !state["speed_valid"].toBool() && !state["vario_valid"].toBool()
            && !state["wind_valid"].toBool() && !state["avg_valid"].toBool()
            && !state["glide_valid"].toBool() && !state["lift_valid"].toBool()
            && state["trail_points"].toInt()==0 && state["thermal_cells"].toInt()==0
            && state["thermal_raw"].toInt()==0 && !state["live_effects_allowed"].toBool();
        bool naviInvalid=true;
        for (auto *n:mWindow.findChildren<Navi*>()) {
            const auto s=n->snapshot();
            naviInvalid=naviInvalid && !s.trackValid && !s.windFromValid && !s.windSpeedValid
                && !s.rawWaypointValid && !s.optimizedWaypointValid && !s.lastLiftValid;
        }
        saveState(invalid && naviInvalid ? "stopped-no-data" : "STOP-STALE");
        mWindow.grab().save(QDir(output).filePath(QString("run%1-stopped.png").arg(mCycle)));
        if (!invalid || !naviInvalid) { mFinished=true;qApp->exit(5);return; }
        ++mCycle;mCheckpoint=0;mCapturing=false;
        if (mCycle<repeats) { if (!load()) { mFinished=true;qApp->exit(6); } }
        else { mFinished=true;qApp->quit(); }
    });
}
