#include "FlightAnalyticsDialog.h"
#include "ui_FlightAnalyticsDialog.h"
#include "Application/ApplicationManager.h"
#include "Hardware/HardwareManager.h"
#include <QFileInfo>
#include <QFontMetrics>
#include <QPainter>
#include <QShowEvent>
#include <QHideEvent>
#include <QCloseEvent>
#include <QThread>
#include <QApplication>
#include <QEvent>
#include <QFontDatabase>
#include <QCryptographicHash>
#include <QFile>
#include <QTextBoundaryFinder>
#include <QTextLayout>
#include <QGlyphRun>
#include <QtMath>
#include <QDebug>
#include <cmath>

namespace {
QFont bitmapFont(int size) {
    QFont font(QStringLiteral("MipFly Arial %1").arg(size));
    font.setPixelSize(size);
    font.setStyleStrategy(QFont::StyleStrategy(QFont::NoAntialias | QFont::NoFontMerging));
    return font;
}
QString datumName(FlightAnalytics::Datum datum) {
    switch (datum) {
    case FlightAnalytics::Datum::Wgs84Ellipsoid: return QStringLiteral("ELL");
    case FlightAnalytics::Datum::Geoid: return QStringLiteral("GEO");
    default: return QStringLiteral("unknown (not MSL)");
    }
}
QString distance(double metres) { return QString::number(metres / 1000, 'f', 1) + " km"; }
struct AnalyticsFace {
    int id = -1;
    QString family;
    QRawFont raw;
    AnalyticsFace() {
        QFile file(":/analytics/fonts/DejaVuSans.ttf");
        if (!file.open(QIODevice::ReadOnly)) return;
        const QByteArray bytes = file.readAll();
        // Refuse corrupted/replaced resources instead of silently using a host face.
        if (QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex()
            != "57f73e11f51999432bf7ab22ce55b6f945d5eca1bf824404cfa9ec2e3718c84e") return;
        raw = QRawFont(bytes, 13, QFont::PreferFullHinting);
        if (!raw.isValid() || raw.familyName() != "DejaVu Sans" || raw.styleName() != "Book") return;
        id = QFontDatabase::addApplicationFont(":/analytics/fonts/DejaVuSans.ttf");
        const auto families = QFontDatabase::applicationFontFamilies(id);
        if (id >= 0 && families.contains(raw.familyName())) family = raw.familyName();
    }
};
const AnalyticsFace &analyticsFace() {
    // All dialog construction/painting is on the GUI thread. Register once and
    // retain it for process lifetime, including after the last view is destroyed.
    static const AnalyticsFace face;
    return face;
}
QFont outlineFont(const QString &family, int size) {
    QFont font(family);
    font.setStyleName("Book");
    font.setPixelSize(size);
    font.setHintingPreference(QFont::PreferFullHinting);
    font.setStyleStrategy(QFont::StyleStrategy(QFont::NoAntialias | QFont::NoFontMerging | QFont::ForceOutline));
    return font;
}
QString escapedUnit(QChar ch) {
    switch (ch.unicode()) {
    case '\\': return QStringLiteral("\\\\");
    case '\n': return QStringLiteral("\\n");
    case '\r': return QStringLiteral("\\r");
    case '\t': return QStringLiteral("\\t");
    default: return QStringLiteral("\\u%1").arg(ch.unicode(), 4, 16, QChar('0'));
    }
}
}

FlightAnalyticsDialog::FlightAnalyticsDialog(const QString &filename, QWidget *parent,
                                           FlightAnalyticsJobService *service, Presentation presentation)
    : QDialog(parent), mPresentation(presentation), ui(new Ui::FlightAnalyticsDialog),
      mFilename(QFileInfo(filename).absoluteFilePath()),
      mService(service ? service : &FlightAnalyticsJobService::instance())
{
    ui->setupUi(this);
    if (mPresentation == Presentation::Embedded) {
        Q_ASSERT(parent);
        setWindowFlags(Qt::Widget);
        setWindowModality(Qt::NonModal);
        setAttribute(Qt::WA_NoMousePropagation);
        setAttribute(Qt::WA_AcceptTouchEvents);
        setFocusPolicy(Qt::StrongFocus);
    } else {
        setWindowFlags(Qt::Dialog | Qt::FramelessWindowHint);
        setWindowModality(Qt::ApplicationModal);
    }
    const auto &face = analyticsFace();
    if (!face.family.isEmpty()) {
        mTitleFont = outlineFont(face.family, 18);
        mFont = outlineFont(face.family, 17);
        mValueFont = outlineFont(face.family, 18);
        mSmallFont = outlineFont(face.family, 13);
        mCoverageFont = face.raw;
    } else {
        // These existing application faces are also bundled as private fallback
        // resources. Never select DejaVu by name after resource loading failed.
        for (int size : {14, 16, 18}) {
            const QString family = QString("MipFly Arial %1").arg(size);
            if (!QFontDatabase().families().contains(family))
                QFontDatabase::addApplicationFont(QString(":/analytics/fonts/MipFlyArial%1.otb").arg(size));
        }
        mFont = bitmapFont(16); mValueFont = bitmapFont(18);
        mTitleFont = bitmapFont(18); mSmallFont = bitmapFont(14);
        mCoverageFont = QRawFont::fromFont(mSmallFont);
        mFontWarning = "Analytics font resource unavailable; compatibility bitmap presentation";
        qWarning() << mFontWarning;
    }
    mStatusTimer.setInterval(30);
    connect(&mStatusTimer, &QTimer::timeout, this, &FlightAnalyticsDialog::refresh);
    if (mService) connect(mService.data(), &QObject::destroyed, this, [this]() {
        if (mRegistered && !mFinished)
            serviceUnavailable("Calculation service was destroyed; close and reopen to retry");
    });
}

FlightAnalyticsDialog::~FlightAnalyticsDialog() { retire(); delete ui; }

const FlightAnalytics::Metric &FlightAnalyticsDialog::metric(int row) const {
    switch (row) {
    case 0: return mResult.duration;
    case 1: return mResult.maximumAltitude;
    case 2: return mResult.maximumAltitudeGain;
    case 3: return mResult.maximumClimb;
    case 4: return mResult.maximumSink;
    case 5: return mResult.tracklogLength;
    default: return mResult.freeDistance;
    }
}
QString FlightAnalyticsDialog::metricLabel(int row) const {
    static const char *labels[] = {"Flight time", "Altitude max", "Altitude gain", "Vario climb",
                                  "Vario sink", "Distance", "Distance max"};
    return QString::fromLatin1(labels[qBound(0, row, 6)]) + (metric(row).partial ? "*" : "");
}
QString FlightAnalyticsDialog::metricText(int row) const {
    const auto &value = metric(row);
    if (!mFinished || !mResult.ok || !value.available) return QString(QChar(0x2014));
    if (row == 0) {
        const qint64 seconds = qRound64(value.value);
        return QStringLiteral("%1:%2:%3").arg(seconds / 3600, 2, 10, QChar('0'))
            .arg(seconds / 60 % 60, 2, 10, QChar('0')).arg(seconds % 60, 2, 10, QChar('0'));
    }
    if (row <= 2) return QString::number(value.value, 'f', 0) + " m";
    if (row <= 4) return (std::signbit(value.value) ? "" : "+") + QString::number(value.value, 'f', 1) + " m/s";
    const auto status = mResult.freeDistanceDetails.status;
    const bool approximate = row == 6 && (status == FlightAnalytics::FreeDistanceStatus::ApproximateTargetMet
                         || status == FlightAnalytics::FreeDistanceStatus::ApproximateLimitReached);
    return (approximate ? "~" : "") + distance(value.value);
}
QRect FlightAnalyticsDialog::contentRect() const {
    return QRect(0, 0, 300, 300);
}
QRect FlightAnalyticsDialog::inPanel(const QRect &local) const { return local.translated(contentRect().topLeft()); }
QRect FlightAnalyticsDialog::rowRect(int row) const { return inPanel(QRect(8, 52+row*26, 284, 26)); }
QRect FlightAnalyticsDialog::labelRect(int row) const { return inPanel(QRect(14, 52+row*26, 138, 26)); }
QRect FlightAnalyticsDialog::valueRect(int row) const { return inPanel(QRect(160, 52+row*26, 126, 26)); }
QRect FlightAnalyticsDialog::titleRect() const { return inPanel(QRect(10, 2, 170, 24)); }
QRect FlightAnalyticsDialog::statusRect() const { return inPanel(QRect(184, 2, 106, 24)); }
QRect FlightAnalyticsDialog::filenameRect() const { return inPanel(QRect(10, 28, 280, 20)); }
QRect FlightAnalyticsDialog::infoFooterRect() const { return inPanel(QRect(10, 260, 280, 18)); }
QString FlightAnalyticsDialog::filenameText() const {
    const QFontMetrics fm(mSmallFont);
    const QString visible = visibleTokens(QFileInfo(mFilename).fileName()).join("");
    if (bundledFontLoaded()) return fm.elidedText(visible, Qt::ElideMiddle, filenameRect().width());
    // The compatibility face has no ellipsis. Reserve a supported ASCII one.
    return fm.elidedText(visible, Qt::ElideMiddle, filenameRect().width()-fm.horizontalAdvance("..."))
        .replace(QChar(0x2026), "...");
}
bool FlightAnalyticsDialog::contextFits(const QString &text) const {
    const QFontMetrics fm(mSmallFont);
    const QRect band = contextRect();
    if (fm.horizontalAdvance(text) > band.width()
        || !band.contains(fm.boundingRect(band, Qt::AlignVCenter, text))) return false;
    // Qt's line rectangle alone does not include arbitrarily stacked accents.
    // Check the shaped glyph ink as well, using the same integer line placement.
    QTextLayout layout(text, mSmallFont);
    QTextOption option; option.setWrapMode(QTextOption::NoWrap);
    layout.setTextOption(option);
    layout.beginLayout();
    QTextLine line = layout.createLine();
    if (line.isValid()) line.setLineWidth(band.width());
    layout.endLayout();
    if (!line.isValid()) return text.isEmpty();
    const QPointF origin(band.x(), band.y() + qFloor((band.height()-line.height())/2));
    for (const QGlyphRun &run : layout.glyphRuns()) {
        const auto glyphs = run.glyphIndexes();
        const auto positions = run.positions();
        for (int i = 0; i < glyphs.size(); ++i) {
            const QRectF ink = run.rawFont().boundingRect(glyphs[i]).translated(positions[i] + origin);
            // Raw outline x bearings can differ by one pixel from hinted mono
            // text placement (e.g. V). The line rectangle measures that width;
            // the additional check is for shaped accent height it omits.
            if (!ink.isEmpty() && (ink.top() < band.top() || ink.bottom() > band.y()+band.height())) return false;
        }
    }
    return true;
}
QStringList FlightAnalyticsDialog::visibleTokens(const QString &text) const {
    QStringList tokens;
    QTextBoundaryFinder boundaries(QTextBoundaryFinder::Grapheme, text);
    int start = 0;
    for (int end = boundaries.toNextBoundary(); end >= 0; end = boundaries.toNextBoundary()) {
        const QString cluster = text.mid(start, end-start);
        start = end;
        const auto points = cluster.toUcs4();
        bool printable = !points.isEmpty();
        for (int i = 0; i < cluster.size(); ++i) {
            if (cluster[i].isHighSurrogate()) {
                if (i+1 < cluster.size() && cluster[i+1].isLowSurrogate()) ++i;
                else printable = false;
            } else if (cluster[i].isLowSurrogate()) printable = false;
        }
        for (uint point : points) {
            const auto category = QChar::category(point);
            printable &= QChar::isPrint(point) && point != '\\'
                && category != QChar::Other_Format && category != QChar::Separator_Line
                && category != QChar::Separator_Paragraph && category != QChar::Other_Surrogate
                && mCoverageFont.supportsCharacter(point);
        }
        if (!points.isEmpty()) {
            const auto first = QChar::category(points.first());
            // A leading combining mark has no base to anchor it inside the band.
            printable &= first != QChar::Mark_NonSpacing && first != QChar::Mark_SpacingCombining
                && first != QChar::Mark_Enclosing;
        }
        if (printable && contextFits(cluster)) tokens << cluster;
        else {
            // Lossless UTF-16 escapes also handle malformed halves and an
            // arbitrarily tall/wide combining cluster. Each escape is indivisible.
            for (QChar ch : cluster) tokens << escapedUnit(ch);
        }
    }
    return tokens;
}
QString FlightAnalyticsDialog::statusText() const {
    if (!mServiceError.isEmpty()) return "Unavailable";
    if (mFinished) {
        if (!mResult.ok) return "ERROR";
        for (int row = 0; row < 7; ++row) if (metric(row).partial) return "PARTIAL";
        return "Ready";
    }
    if (!mService || !mRequest) return "Unavailable";
    return mService->status(mRequest) == FlightAnalyticsJobService::Status::Waiting
        && mService->activeRequestId() != 0 ? "Waiting" : "Loading";
}
QStringList FlightAnalyticsDialog::contextPages(int row) const {
    const QString status = statusText();
    if (mContextStatus != status) { mContextCache.clear(); mContextStatus = status; }
    const auto cached = mContextCache.constFind(row);
    if (cached != mContextCache.constEnd()) return cached.value();
    QStringList notes;
    if (!mServiceError.isEmpty()) notes << "Offline calculation unavailable" << mServiceError;
    else if (!mFinished) notes << (statusText() == "Waiting" ? "Waiting for previous calculation" : "Calculating offline IGC metrics");
    else if (!mResult.ok) notes << "Unable to read flight" << mResult.error;
    else {
        const auto &value = metric(row);
        if (!value.available) notes << value.unavailableReason;
        notes << value.definition;
        if (value.partial) notes << "* Partial data: exclusions affect this metric";
        if (row == 0) notes << "Elapsed time between eligible recorded timestamps; includes gaps; not airborne time";
        if (row == 1) notes << "Maximum eligible GNSS altitude in recorded datum; not AGL";
        if (row == 1 || row == 2) {
            notes << "GNSS datum: " + datumName(value.datum);
            notes << (mResult.gnssAvailabilityInferred ? "GNSS availability inferred" : "GNSS availability: reader metadata");
            notes << mResult.gnssMetadata.declaration;
            if (row == 2) {
                notes << "Maximum eligible GNSS altitude relative to the first eligible GNSS altitude";
                notes << mResult.altitudeGainReference;
                // The calculator establishes the reference with eligible GNSS
                // maximum altitude, not by testing the reference's numeric value.
                if (mResult.maximumAltitude.available && mResult.altitudeReferenceTimeMs >= 0)
                    notes << QString("Reference: %1 m at %2 ms").arg(mResult.altitudeReferenceMeters).arg(mResult.altitudeReferenceTimeMs);
                else notes << "Reference unavailable: no eligible GNSS altitude";
            }
        }
        if (row == 3 || row == 4) {
            QString channel = "no eligible channel";
            if (value.channel == FlightAnalytics::Channel::Pressure) channel = "pressure channel";
            else if (value.channel == FlightAnalytics::Channel::Gnss) channel = "GNSS channel";
            notes << "Extreme 15-second least-squares vertical rate; " + channel;
        }
        if (row == 5) notes << "Accepted cumulative GPS track distance; excluded segments are not bridged";
        const auto &d = mResult.diagnostics;
        notes << QString("Fixes %1; invalid %2; gaps %3; outliers %4").arg(d.validPositionFixes)
            .arg(d.invalidFixRecords).arg(d.excludedTrackGaps).arg(d.excludedTrackOutliers);
        if (row == 6) {
            const auto &f = mResult.freeDistanceDetails;
            switch (f.status) {
            case FlightAnalytics::FreeDistanceStatus::ExactEligiblePoints: notes << "Exact: exhaustive on eligible points"; break;
            case FlightAnalytics::FreeDistanceStatus::ApproximateTargetMet: notes << "~ Approximate: target met"; break;
            case FlightAnalytics::FreeDistanceStatus::ApproximateLimitReached: notes << "~ Approximate: limit reached"; break;
            default: notes << "Free Distance unavailable"; break;
            }
            notes << f.stopReason << "Bounded optimized free distance using up to four chronological legs within an eligible uninterrupted GPS run; not official contest scoring";
            if (value.available && f.boundsAvailable) {
                notes << QString("Model bounds: %1 to %2 m").arg(f.lowerBoundMeters, 0, 'g', 12).arg(f.upperBoundMeters, 0, 'g', 12);
                notes << QString("Geometric-model gap: %1 m").arg(f.gapMeters, 0, 'g', 12);
                if (f.relativeGapAvailable) notes << QString("Relative model gap: %1%").arg(f.relativeGap * 100, 0, 'g', 8);
                notes << f.boundKind;
            }
            notes << QString("Eligible %1; quarantined %2; invalid %3; runs %4").arg(f.eligiblePoints)
                .arg(f.quarantinedPoints).arg(f.invalidPoints).arg(f.runs);
            notes << QString("Excluded: gaps %1; time %2; outlier edges %3").arg(f.excludedGaps)
                .arg(f.excludedNonpositiveTimes).arg(f.excludedOutlierEdges);
            notes << f.method << f.eligibilityPolicy;
        }
        notes << mResult.policyDescription << mResult.diagnostics.warnings;
    }
    if (!mFontWarning.isEmpty()) notes << mFontWarning;
    notes << "File: " + mFilename;
    if (mFinished && mResult.ok && metric(row).available) notes.prepend(metricLabel(row) + ": " + metricText(row));
    QStringList pages;
    for (const QString &note : notes) {
        QString page;
        for (const QString &token : visibleTokens(note)) {
            if (!page.isEmpty() && !contextFits(page + token)) {
                pages << page; page.clear();
            }
            page += token;
        }
        if (!page.isEmpty()) pages << page;
    }
    if (pages.isEmpty()) pages << "No additional context";
    mContextCache.insert(row, pages);
    return pages;
}
QRect FlightAnalyticsDialog::contextRect() const {
    return inPanel(QRect(10, 236, 280, 22));
}
QString FlightAnalyticsDialog::contextText() const {
    const auto pages = contextPages(mSelected);
    return pages.at(mPage % pages.size());
}
void FlightAnalyticsDialog::refresh() {
    QString description = QFileInfo(mFilename).fileName() + " | " + statusText();
    for (int row = 0; row < 7; ++row) description += " | " + metricLabel(row) + ": " + metricText(row);
    setAccessibleName("Offline flight analytics");
    setAccessibleDescription(description + " | " + contextText());
    update();
}
void FlightAnalyticsDialog::serviceUnavailable(const QString &reason) {
    mRequest = 0;
    mServiceError = reason;
    mContextCache.clear();
    mStatusTimer.stop();
    mPage = 0;
    refresh();
}
bool FlightAnalyticsDialog::event(QEvent *event) {
    if (mPresentation == Presentation::Embedded) {
        switch (event->type()) {
        case QEvent::MouseButtonPress: case QEvent::MouseButtonRelease:
        case QEvent::MouseButtonDblClick: case QEvent::MouseMove: case QEvent::Wheel:
        case QEvent::TouchBegin: case QEvent::TouchUpdate: case QEvent::TouchEnd: case QEvent::TouchCancel:
            event->accept(); return true;
        default: break;
        }
    }
    return QDialog::event(event);
}
void FlightAnalyticsDialog::showEvent(QShowEvent *event) {
    QDialog::showEvent(event);
    if (mRegistered) return;
    mLandscape = ApplicationManager::instance().landscapeMode();
    setFixedSize(mLandscape ? QSize(400, 300) : QSize(300, 400));
    move(0, 0);
    mRegistered = true;
    ApplicationManager::instance().pushNewWidget(this);
    auto &hardware = HardwareManager::instance();
    connect(&hardware, &HardwareManager::gpioPressed, this, &FlightAnalyticsDialog::gpioPressed);
    connect(&hardware, &HardwareManager::gpioLongPressed, this, &FlightAnalyticsDialog::gpioLongPressed);
    connect(&hardware, &HardwareManager::gpioRepeatedPressed, this, &FlightAnalyticsDialog::gpioRepeatedPressed);
    mFinished = false; mResult = FlightAnalytics::Result(); mSelected = 0; mPage = 0;
    mServiceError.clear();
    mContextCache.clear();
    if (mService) mRequest = mService->submit(mFilename, this,
        [this](FlightAnalyticsJobService::RequestId id, FlightAnalytics::Result result) {
            Q_ASSERT(QThread::currentThread() == qApp->thread());
            if (id != mRequest || !mRegistered || !isVisible()) return;
            mRequest = 0; mResult = std::move(result); mFinished = true;
            mContextCache.clear();
            mPage = 0; mStatusTimer.stop(); refresh();
        });
    if (!mRequest) {
        serviceUnavailable("Calculation service cannot accept this request; close and reopen to retry");
        return;
    }
    mStatusTimer.start(); refresh();
}
void FlightAnalyticsDialog::retire() {
    const auto request = mRequest; mRequest = 0;
    if (mService && request) mService->cancel(request);
    mStatusTimer.stop();
    if (!mRegistered) return;
    mRegistered = false;
    disconnect(&HardwareManager::instance(), nullptr, this, nullptr);
    ApplicationManager::instance().deleteWidget(this);
}
void FlightAnalyticsDialog::hideEvent(QHideEvent *event) { retire(); QDialog::hideEvent(event); }
void FlightAnalyticsDialog::closeEvent(QCloseEvent *event) { retire(); QDialog::closeEvent(event); }
bool FlightAnalyticsDialog::acceptsKeys() const {
    return mRegistered && isVisible() && ApplicationManager::instance().isActiveWidget(const_cast<FlightAnalyticsDialog *>(this));
}
void FlightAnalyticsDialog::gpioPressed(int button) {
    if (!acceptsKeys()) return;
    if (button == 1) { reject(); return; }
    if (button == ApplicationManager::instance().getUpButton()) { mSelected = (mSelected + 6) % 7; mPage = 0; }
    else if (button == ApplicationManager::instance().getDownButton()) { mSelected = (mSelected + 1) % 7; mPage = 0; }
    else if (button == 4) mPage = (mPage + 1) % contextPages(mSelected).size();
    refresh();
}
void FlightAnalyticsDialog::gpioLongPressed(int button) { if (button == 1) gpioPressed(button); }
void FlightAnalyticsDialog::gpioRepeatedPressed(int button) {
    if (button == ApplicationManager::instance().getUpButton() || button == ApplicationManager::instance().getDownButton()) gpioPressed(button);
}
void FlightAnalyticsDialog::paintEvent(QPaintEvent *) {
    QPainter painter(this);
    painter.setRenderHint(QPainter::TextAntialiasing, false);
    painter.setRenderHint(QPainter::Antialiasing, false);
    painter.fillRect(rect(), Qt::white);
    // Physical SETUP location: bottom button on the right in Landscape,
    // leftmost button below in Portrait. Round the half-pixel zone centers up.
    // This is a passive indicator; the full viewport remains the input boundary.
    QPolygon arrow;
    arrow << QPoint(-20,-5) << QPoint(0,-5) << QPoint(0,-14)
          << QPoint(20,0) << QPoint(0,14) << QPoint(0,5) << QPoint(-20,5);
    for (QPoint &point : arrow)
        point = mLandscape ? QPoint(350,263) + point
                           : QPoint(38,350) + QPoint(-point.y(),point.x());
    painter.setPen(Qt::NoPen); painter.setBrush(Qt::black);
    painter.drawPolygon(arrow);
    painter.setPen(Qt::black); painter.setFont(mTitleFont);
    painter.drawText(titleRect(), Qt::AlignVCenter, "Analytics");
    painter.setFont(mSmallFont);
    painter.drawText(statusRect(), Qt::AlignRight | Qt::AlignVCenter, statusText());
    painter.drawText(filenameRect(), Qt::AlignVCenter, filenameText());
    const QPoint origin = contentRect().topLeft();
    painter.drawLine(origin+QPoint(10,50), origin+QPoint(289,50));
    for (int row = 0; row < 7; ++row) {
        const bool selected = row == mSelected;
        if (selected) painter.fillRect(rowRect(row), Qt::black);
        painter.setPen(selected ? Qt::white : Qt::black); painter.setFont(mFont);
        painter.drawText(labelRect(row), Qt::AlignVCenter, metricLabel(row));
        const QRect value = valueRect(row);
        const QString text = metricText(row);
        if (!bundledFontLoaded() && text == QString(QChar(0x2014))) {
            painter.fillRect(QRect(value.right()-mValueFont.pixelSize(), value.center().y(), mValueFont.pixelSize(), 2), painter.pen().color());
        } else {
            painter.setFont(mValueFont);
            const QFontMetrics fm(mValueFont);
            const bool fits = fm.horizontalAdvance(text) <= value.width()
                && value.contains(fm.boundingRect(value, Qt::AlignRight | Qt::AlignVCenter, text));
            // Unusual full values remain available through ENTER, never clipped
            // or rounded to fit. The selected sizes and family remain fixed.
            painter.drawText(value, Qt::AlignRight | Qt::AlignVCenter, fits ? text : QStringLiteral("ENTER value"));
        }
    }
    painter.setPen(Qt::black); painter.setFont(mSmallFont);
    painter.drawText(contextRect(), Qt::AlignVCenter, contextText());
    const auto pages = contextPages(mSelected);
    painter.drawText(infoFooterRect(), Qt::AlignVCenter, QString("ENTER Info %1/%2").arg(mPage+1).arg(pages.size()));
}
