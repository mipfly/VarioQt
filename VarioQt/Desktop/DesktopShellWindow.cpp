#include "Desktop/DesktopShellWindow.h"
#include "Desktop/DesktopIgc.h"
#include "Desktop/DesktopRawFeed.h"
#include "Desktop/DesktopResourceDialog.h"
#include "Desktop/DesktopSession.h"
#include "Desktop/DesktopSimClock.h"
#include <QSlider>
#include "Application/ApplicationManager.h"
#include "Application/VarioQSettings.h"
#include "GlobalDefines.h"
#include "Hardware/DisplayPanel.h"
#include "Hardware/HardwareManager.h"
#include "Hardware/SysGpio.h"
#include "Ui/DynamicUi.h"
#include "mainui.h"

#include <QApplication>
#include <QCloseEvent>
#include <QComboBox>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QGraphicsProxyWidget>
#include <QGraphicsScene>
#include <QGraphicsView>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPixmap>
#include <QPolygon>
#include <QPushButton>
#include <QRegion>
#include <QSignalBlocker>
#include <QTransform>
#include <QVBoxLayout>
#include <QXmlStreamReader>

namespace {
const QString DarkThemeKey = QStringLiteral("Display/DarkTheme");
bool g_restartRequested = false;
QStringList g_restartArgs;

class BezelCanvas : public QWidget {
public:
    explicit BezelCanvas(std::function<void(const QSize &)> onLayout, QWidget *parent = nullptr)
        : QWidget(parent), mOnLayout(std::move(onLayout)) {}

    QSize sizeHint() const override { return QSize(664, 664); }
    bool hasHeightForWidth() const override { return true; }
    int heightForWidth(int w) const override { return w; }

protected:
    void resizeEvent(QResizeEvent *event) override
    {
        QWidget::resizeEvent(event);
        if (mOnLayout) mOnLayout(size());
    }

private:
    std::function<void(const QSize &)> mOnLayout;
};

QRegion chamferRegionFor(const QSize &sz, bool landscape)
{
    const int w = sz.width();
    const int h = sz.height();
    QPolygon poly;
    if (!landscape) {
        const int cx = qRound(w * 0.0566);
        const int cy = qRound(h * 0.0440);
        poly << QPoint(cx, 0) << QPoint(w - cx, 0) << QPoint(w, cy)
             << QPoint(w, h) << QPoint(0, h) << QPoint(0, cy);
    } else {
        const int cx = qRound(w * 0.0440);
        const int cy = qRound(h * 0.0566);
        poly << QPoint(cx, 0) << QPoint(w, 0) << QPoint(w, h)
             << QPoint(cx, h) << QPoint(0, h - cy) << QPoint(0, cy);
    }
    return QRegion(poly);
}

bool validateUiXml(const QString &path, bool &outLandscape, bool &hasDeviceTag, QString &errMsg)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        errMsg = QStringLiteral("Cannot open XML file.");
        return false;
    }
    QXmlStreamReader xr(&f);
    int pages = 0;
    bool inHead = false;
    hasDeviceTag = false;
    outLandscape = false;
    while (!xr.atEnd()) {
        xr.readNext();
        if (xr.isStartElement()) {
            if (xr.name() == QLatin1String("head")) inHead = true;
            else if (inHead && xr.name() == QLatin1String("device")) {
                hasDeviceTag = true;
                outLandscape = (xr.readElementText().trimmed() == QLatin1String("400x300"));
            } else if (xr.name() == QLatin1String("page")) {
                ++pages;
            }
        } else if (xr.isEndElement() && xr.name() == QLatin1String("head")) {
            inHead = false;
        }
    }
    if (xr.hasError()) {
        errMsg = xr.errorString();
        return false;
    }
    if (pages <= 0) {
        errMsg = QStringLiteral("XML contains no <page> elements.");
        return false;
    }
    return true;
}
} // namespace

bool DesktopShellWindow::restartRequested() { return g_restartRequested; }
QStringList DesktopShellWindow::restartArgs() { return g_restartArgs; }
void DesktopShellWindow::clearRestartRequested() { g_restartRequested = false; g_restartArgs.clear(); }

DesktopShellWindow::DesktopShellWindow(mainui &screen, const QStringList &cliArgs, QWidget *parent)
    : QMainWindow(parent), mScreen(screen), mCliArgs(cliArgs),
      mLandscape(ApplicationManager::instance().landscapeMode())
{
    setWindowTitle(QStringLiteral("OneX Desktop Simulator"));
    VarioQSettings s;
    mDarkTheme = s.value(DarkThemeKey, false).toBool();
    mNativeMode = s.value(QStringLiteral("Desktop/DisplayRenderMode"), QStringLiteral("st7306")).toString() != QStringLiteral("rgb");

    if (DesktopIgc::requested())
        mIgc = new DesktopIgc(mScreen, this, false);

    setupUi();
    applyTheme(mDarkTheme);

    qApp->installEventFilter(this);
    connect(&mPollTimer, &QTimer::timeout, this, &DesktopShellWindow::onPollStatus);
    mPollTimer.start(200);
    connect(&mNativeRefreshTimer, &QTimer::timeout, this, &DesktopShellWindow::onRefreshNativeDisplay);
    mNativeRefreshTimer.start(100);
}

DesktopShellWindow::~DesktopShellWindow()
{
    releaseAllButtons();
    if (mProxy) mProxy->setWidget(nullptr);
    if (qApp) qApp->removeEventFilter(this);
}

QPushButton *DesktopShellWindow::virtualButton(int buttonNumber) const
{
    return (buttonNumber >= 1 && buttonNumber <= 4) ? mButtons[buttonNumber - 1] : nullptr;
}

QSize DesktopShellWindow::logicalScreenSize() const
{
    return mScreen.size();
}

QRect DesktopShellWindow::viewGeometryInShell() const
{
    if (!mView) return QRect();
    return QRect(mView->mapTo(this, QPoint(0, 0)), mView->size());
}

QRectF DesktopShellWindow::mappedSceneBoundsInViewport() const
{
    if (!mView) return QRectF();
    const QSize lsz = logicalScreenSize();
    const QPolygon mapped = mView->mapFromScene(QRectF(0, 0, lsz.width(), lsz.height()));
    return mapped.boundingRect();
}

void DesktopShellWindow::releaseAllButtons()
{
    for (int i = 0; i < 4; ++i) {
        if (mPins[i]) mPins[i]->setSimulatorPressed(false);
        if (mButtons[i]) mButtons[i]->setDown(false);
    }
}

bool DesktopShellWindow::eventFilter(QObject *watched, QEvent *event)
{
    if (event->type() == QEvent::WindowDeactivate || event->type() == QEvent::ApplicationDeactivate) {
        releaseAllButtons();
    } else if (event->type() == QEvent::Leave) {
        for (int i = 0; i < 4; ++i) {
            if (watched == mButtons[i] && mPins[i]) {
                mPins[i]->setSimulatorPressed(false);
                mButtons[i]->setDown(false);
            }
        }
    }
    return QMainWindow::eventFilter(watched, event);
}

void DesktopShellWindow::showEvent(QShowEvent *event)
{
    QMainWindow::showEvent(event);
    if (mBezelHost) {
        updateBezelLayout(mBezelHost->size());
        QTimer::singleShot(0, this, [this] {
            if (mBezelHost) updateBezelLayout(mBezelHost->size());
        });
    }
}

void DesktopShellWindow::closeEvent(QCloseEvent *event)
{
    releaseAllButtons();
    QMainWindow::closeEvent(event);
}

void DesktopShellWindow::updateBezelLayout(const QSize &avail)
{
    const int side = qMin(avail.width(), avail.height());
    if (side <= 0) return;
    const int ox = (avail.width() - side) / 2;
    const int oy = (avail.height() - side) / 2;

    mBgLabel->setGeometry(ox, oy, side, side);
    mBgLabel->setPixmap(mBaseBezel.scaled(side, side, Qt::KeepAspectRatio, Qt::SmoothTransformation));

    const QRectF scrFrac = mLandscape
        ? QRectF(0.14537, 0.27072, 0.60278, 0.45208)
        : QRectF(0.27720, 0.14537, 0.45208, 0.60278);
    const QRect scrRect(ox + qRound(side * scrFrac.x()), oy + qRound(side * scrFrac.y()),
                        qRound(side * scrFrac.width()), qRound(side * scrFrac.height()));
    mView->setGeometry(scrRect);
    mView->setMask(chamferRegionFor(scrRect.size(), mLandscape));
    if (mNativeOverlay) {
        mNativeOverlay->setGeometry(scrRect);
        mNativeOverlay->setMask(chamferRegionFor(scrRect.size(), mLandscape));
        if (mNativeMode && !mSt7306.decodedImage().isNull()) {
            mNativeOverlay->setPixmap(QPixmap::fromImage(
                mSt7306.decodedImage().scaled(scrRect.size(), Qt::IgnoreAspectRatio, Qt::FastTransformation)));
        }
    }

    const QSize logicalSz(mLandscape ? LCD_HEIGHT : LCD_WIDTH, mLandscape ? LCD_WIDTH : LCD_HEIGHT);
    const QRectF targetScene(0, 0, logicalSz.width(), logicalSz.height());
    mScreen.setFixedSize(logicalSz);
    if (mProxy) mProxy->setGeometry(targetScene);
    mView->setSceneRect(targetScene);
    mView->fitInView(targetScene, Qt::IgnoreAspectRatio);

    const QRectF btnFrac[4] = {
        mLandscape ? QRectF(0.75833, 0.60741, 0.07315, 0.11759) : QRectF(0.27500, 0.75833, 0.11759, 0.07315),
        mLandscape ? QRectF(0.75833, 0.50186, 0.07315, 0.09444) : QRectF(0.40370, 0.75833, 0.09444, 0.07315),
        mLandscape ? QRectF(0.75833, 0.39630, 0.07315, 0.09537) : QRectF(0.50833, 0.75833, 0.09537, 0.07315),
        mLandscape ? QRectF(0.75833, 0.26759, 0.07315, 0.11852) : QRectF(0.61389, 0.75833, 0.11852, 0.07315),
    };
    for (int i = 0; i < 4; ++i) {
        if (!mButtons[i]) continue;
        mButtons[i]->setGeometry(ox + qRound(side * btnFrac[i].x()),
                                 oy + qRound(side * btnFrac[i].y()),
                                 qRound(side * btnFrac[i].width()),
                                 qRound(side * btnFrac[i].height()));
    }
}

void DesktopShellWindow::setupUi()
{
    auto *central = new QWidget(this);
    auto *root = new QVBoxLayout(central);
    root->setContentsMargins(10, 8, 10, 8);
    root->setSpacing(6);

    // Compact simulator configuration toolbar (separate from simulated hardware buttons)
    auto *bar = new QHBoxLayout;
    bar->setSpacing(6);

    bar->addWidget(new QLabel(QStringLiteral("UI:"), central));
    mProfileBox = new QComboBox(central);
    refreshProfiles();
    connect(mProfileBox, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &DesktopShellWindow::onProfileChanged);
    bar->addWidget(mProfileBox);

    auto *openUiBtn = new QPushButton(QStringLiteral("Open UI..."), central);
    connect(openUiBtn, &QPushButton::clicked, this, &DesktopShellWindow::onOpenExternalUi);
    bar->addWidget(openUiBtn);

    auto *resBtn = new QPushButton(QStringLiteral("Resources..."), central);
    connect(resBtn, &QPushButton::clicked, this, &DesktopShellWindow::onOpenResources);
    bar->addWidget(resBtn);

    bar->addWidget(new QLabel(QStringLiteral("Panel:"), central));
    mPanelBox = new QComboBox(central);
    mPanelBox->addItem(QStringLiteral("RBW"), QStringLiteral("rbw"));
    mPanelBox->addItem(QStringLiteral("Mono"), QStringLiteral("mono"));
    {
        const QSignalBlocker b(mPanelBox);
        mPanelBox->setCurrentIndex(DisplayPanel::configuredPanel() == DisplayPanelType::Rbw ? 0 : 1);
    }
    connect(mPanelBox, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &DesktopShellWindow::onPanelChanged);
    bar->addWidget(mPanelBox);

    mRenderModeBox = new QComboBox(central);
    mRenderModeBox->addItem(QStringLiteral("ST7306 Native"), QStringLiteral("st7306"));
    mRenderModeBox->addItem(QStringLiteral("Logical RGB"), QStringLiteral("rgb"));
    {
        const QSignalBlocker b(mRenderModeBox);
        mRenderModeBox->setCurrentIndex(mNativeMode ? 0 : 1);
    }
    connect(mRenderModeBox, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &DesktopShellWindow::onRenderModeChanged);
    bar->addWidget(mRenderModeBox);

    mOrientBtn = new QPushButton(mLandscape ? QStringLiteral("Landscape 400x300") : QStringLiteral("Portrait 300x400"), central);
    connect(mOrientBtn, &QPushButton::clicked, this, &DesktopShellWindow::onToggleOrientation);
    bar->addWidget(mOrientBtn);

    mThemeBtn = new QPushButton(mDarkTheme ? QStringLiteral("Theme: Dark") : QStringLiteral("Theme: Light"), central);
    connect(mThemeBtn, &QPushButton::clicked, this, &DesktopShellWindow::onToggleTheme);
    bar->addWidget(mThemeBtn);

    const bool rawActive = DesktopRawFeed::instance().requested();
    mPlayBtn = new QPushButton(rawActive ? QStringLiteral("Play RAW") : QStringLiteral("Play IGC"), central);
    connect(mPlayBtn, &QPushButton::clicked, this, &DesktopShellWindow::onPlayPause);
    mPlayBtn->setEnabled(mIgc != nullptr || rawActive);
    bar->addWidget(mPlayBtn);

    mStopBtn = new QPushButton(rawActive ? QStringLiteral("Stop RAW") : QStringLiteral("Stop IGC"), central);
    connect(mStopBtn, &QPushButton::clicked, this, &DesktopShellWindow::onStop);
    mStopBtn->setEnabled(mIgc != nullptr || rawActive);
    bar->addWidget(mStopBtn);

    mRestartBtn = new QPushButton(QStringLiteral("|<"), central);
    mRestartBtn->setToolTip(QStringLiteral("Restart from beginning"));
    connect(mRestartBtn, &QPushButton::clicked, this, &DesktopShellWindow::onRestart);
    mRestartBtn->setEnabled(rawActive);
    bar->addWidget(mRestartBtn);

    mSpeedBox = new QComboBox(central);
    if (rawActive) {
        mSpeedBox->addItem(QStringLiteral("0.5x"), 0.5);
        mSpeedBox->addItem(QStringLiteral("1x"), 1.0);
        mSpeedBox->addItem(QStringLiteral("2x"), 2.0);
        mSpeedBox->addItem(QStringLiteral("5x"), 5.0);
        mSpeedBox->addItem(QStringLiteral("10x"), 10.0);
        const double prefSpd = VarioQSettings().value(QStringLiteral("Desktop/PreferredSpeed"), 1.0).toDouble();
        const int sIdx = mSpeedBox->findData(prefSpd);
        mSpeedBox->setCurrentIndex(sIdx >= 0 ? sIdx : 1);
        DesktopRawFeed::instance().setSpeed(mSpeedBox->currentData().toDouble());
    } else {
        mSpeedBox->addItem(QStringLiteral("1x"), 1.0);
        mSpeedBox->addItem(QStringLiteral("5x"), 5.0);
        mSpeedBox->addItem(QStringLiteral("10x"), 10.0);
    }
    mSpeedBox->setEnabled(mIgc != nullptr || rawActive);
    connect(mSpeedBox, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &DesktopShellWindow::onSpeedChanged);
    bar->addWidget(mSpeedBox);

    auto *quitBtn = new QPushButton(QStringLiteral("Quit"), central);
    connect(quitBtn, &QPushButton::clicked, this, &DesktopShellWindow::close);
    bar->addWidget(quitBtn);

    root->addLayout(bar);

    if (rawActive) {
        auto *timelineBar = new QHBoxLayout;
        timelineBar->setSpacing(8);
        mTimelineSlider = new QSlider(Qt::Horizontal, central);
        mTimelineSlider->setRange(0, int(DesktopRawFeed::instance().totalDurationMs() / 1000));
        connect(mTimelineSlider, &QSlider::sliderPressed, this, [this]() { mSliderDragging = true; });
        connect(mTimelineSlider, &QSlider::sliderReleased, this, &DesktopShellWindow::onSeekSliderReleased);
        timelineBar->addWidget(mTimelineSlider, 1);

        mTimelineLabel = new QLabel(QStringLiteral("UTC --:--:-- | Rec 00:00:00 / 00:00:00 | Eff 0.0x"), central);
        timelineBar->addWidget(mTimelineLabel);
        root->addLayout(timelineBar);
    }

    mBaseBezel = QPixmap(QStringLiteral(":/desktop/device.png"));
    if (mLandscape)
        mBaseBezel = mBaseBezel.transformed(QTransform().rotate(-90), Qt::SmoothTransformation);

    mBezelHost = new BezelCanvas([this](const QSize &avail) { updateBezelLayout(avail); }, central);
    mBezelHost->setMinimumSize(420, 420);
    mBezelHost->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);

    mBgLabel = new QLabel(mBezelHost);
    mBgLabel->setScaledContents(false);

    // Detach & hide mScreen before embedding in QGraphicsScene so X11 window state doesn't distort proxy bounds
    const QSize logicalSz(mLandscape ? LCD_HEIGHT : LCD_WIDTH, mLandscape ? LCD_WIDTH : LCD_HEIGHT);
    mScreen.hide();
    mScreen.setParent(nullptr);
    mScreen.setFixedSize(logicalSz);

    auto *scene = new QGraphicsScene(0, 0, logicalSz.width(), logicalSz.height(), this);
    mProxy = scene->addWidget(&mScreen);
    mProxy->setGeometry(QRectF(0, 0, logicalSz.width(), logicalSz.height()));
    mScreen.show();

    mView = new QGraphicsView(scene, mBezelHost);
    mView->setFrameShape(QFrame::NoFrame);
    mView->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    mView->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    mView->setRenderHint(QPainter::SmoothPixmapTransform, false);
    mView->setInteractive(true);

    mNativeOverlay = new QLabel(mBezelHost);
    mNativeOverlay->setAttribute(Qt::WA_TransparentForMouseEvents, true);
    mNativeOverlay->setScaledContents(false);
    mNativeOverlay->setVisible(mNativeMode);

    auto &hw = HardwareManager::instance();
    const char *tips[4] = {
        "Button 1 (Return / Long: Menu) [Q / A]",
        "Button 2 (Prev Page / Menu Up-Down by orientation) [W / S]",
        "Button 3 (Next Page / Menu Down-Up by orientation) [E / D]",
        "Button 4 (Confirm / Long: Power) [R / F]"
    };
    for (int i = 0; i < 4; ++i) {
        auto *pin = new SysGpio(-1, i + 1, this);
        mPins[i] = pin;
        pin->setLongPressTimeout(i == 3 ? 250 : 300, i == 3 ? 50 : 25);
        connect(pin, &SysGpio::gpioDown, &hw, &HardwareManager::gpioDown, Qt::QueuedConnection);
        connect(pin, &SysGpio::gpioReleased, &hw, &HardwareManager::gpioReleased, Qt::QueuedConnection);
        connect(pin, &SysGpio::gpioPressed, &hw, &HardwareManager::gpioPressed, Qt::QueuedConnection);
        connect(pin, &SysGpio::gpioLongPressed, &hw, &HardwareManager::gpioLongPressed, Qt::QueuedConnection);
        connect(pin, &SysGpio::gpioRepeatPressed, &hw, &HardwareManager::gpioRepeatedPressed, Qt::QueuedConnection);
        pin->setDirection(SysGpio::PinDirection::Input);

        auto *btn = new QPushButton(mBezelHost);
        mButtons[i] = btn;
        btn->setToolTip(QString::fromLatin1(tips[i]));
        btn->setCursor(Qt::PointingHandCursor);
        btn->setFocusPolicy(Qt::NoFocus);
        btn->installEventFilter(this);
        btn->setStyleSheet(QStringLiteral(
            "QPushButton { background: transparent; border: none; border-radius: 3px; }"
            "QPushButton:hover { border: 2px solid rgba(255,255,255,160); background: rgba(255,255,255,20); }"
            "QPushButton:pressed { border: 2px solid #ffffff; background: rgba(0,0,0,80); }"));
        connect(btn, &QPushButton::pressed, this, [pin] { pin->setSimulatorPressed(true); });
        connect(btn, &QPushButton::released, this, [pin] { pin->setSimulatorPressed(false); });
    }

    root->addWidget(mBezelHost, 1);

    mStatusLabel = new QLabel(central);
    root->addWidget(mStatusLabel);

    setCentralWidget(central);
    resize(700, 740);
    onPollStatus();
}

void DesktopShellWindow::refreshProfiles()
{
    const QSignalBlocker b(mProfileBox);
    mProfileBox->clear();
    const QString current = DynamicUi::uiFile();
    const QStringList files = QDir(QStringLiteral("ui")).entryList(QStringList() << QStringLiteral("*.xml"), QDir::Files, QDir::Name);
    for (const QString &f : files) mProfileBox->addItem(f, f);
    const int idx = mProfileBox->findData(current);
    if (idx >= 0) mProfileBox->setCurrentIndex(idx);
}

void DesktopShellWindow::applyTheme(bool dark)
{
    mDarkTheme = dark;
    mThemeBtn->setText(dark ? QStringLiteral("Theme: Dark") : QStringLiteral("Theme: Light"));
    centralWidget()->setStyleSheet(dark
        ? QStringLiteral("QWidget { background: #1c2026; color: #e2e6ed; }"
                         "QPushButton, QComboBox { background: #2c313a; color: #e6e9ee; border: 1px solid #3d434e; padding: 4px 8px; border-radius: 4px; }")
        : QString());
}

void DesktopShellWindow::requestControlledRestart()
{
    releaseAllButtons();
    if (mIgc) mIgc->stop();
    if (g_restartArgs.isEmpty()) {
        g_restartArgs = DesktopSession::buildCliArgsForSession(DesktopSession::currentFromRuntime(mCliArgs));
    }
    g_restartRequested = true;
    QCoreApplication::quit();
}

void DesktopShellWindow::onProfileChanged(int index)
{
    if (index < 0) return;
    const QString selected = mProfileBox->itemData(index).toString();
    if (selected.isEmpty() || selected == DynamicUi::uiFile()) return;
    bool xmlLandscape = false, hasDevice = false;
    QString err;
    if (!validateUiXml(QDir(QStringLiteral("ui")).filePath(selected), xmlLandscape, hasDevice, err)) {
        QMessageBox::warning(this, QStringLiteral("Invalid UI XML"), err);
        refreshProfiles();
        return;
    }
    DynamicUi::setUiFile(selected);
    if (hasDevice) {
        VarioQSettings s;
        s.setValue(QStringLiteral("ApplicationManager/landscapeMode"), xmlLandscape);
        s.sync();
    }
    requestControlledRestart();
}

void DesktopShellWindow::onOpenExternalUi()
{
    const QString file = QFileDialog::getOpenFileName(this, QStringLiteral("Open UI XML Profile"), QDir::homePath(),
                                                      QStringLiteral("UI XML (*.xml)"));
    if (file.isEmpty()) return;
    bool xmlLandscape = false, hasDevice = false;
    QString err;
    if (!validateUiXml(file, xmlLandscape, hasDevice, err)) {
        QMessageBox::warning(this, QStringLiteral("Invalid UI XML"), err);
        return;
    }
    const QString base = QFileInfo(file).fileName();
    const QString dest = QDir(QStringLiteral("ui")).filePath(base);
    QFile::remove(dest);
    if (!QFile::copy(file, dest)) {
        QMessageBox::warning(this, QStringLiteral("Import Failed"), QStringLiteral("Could not copy XML into isolated runtime."));
        return;
    }
    DynamicUi::setUiFile(base);
    if (hasDevice) {
        VarioQSettings s;
        s.setValue(QStringLiteral("ApplicationManager/landscapeMode"), xmlLandscape);
        s.sync();
    }
    requestControlledRestart();
}

void DesktopShellWindow::onOpenResources()
{
    const DesktopSessionConfig current = DesktopSession::currentFromRuntime(mCliArgs);
    DesktopResourceDialog dlg(current, this);
    if (dlg.exec() == QDialog::Accepted && dlg.applied() && dlg.needsRestart()) {
        g_restartArgs = DesktopSession::buildCliArgsForSession(dlg.config());
        requestControlledRestart();
    }
}

void DesktopShellWindow::onPanelChanged(int index)
{
    if (index < 0) return;
    VarioQSettings s;
    s.setValue(DisplayPanel::PanelKey, mPanelBox->itemData(index).toString());
    s.sync();
    requestControlledRestart();
}

void DesktopShellWindow::onRenderModeChanged(int index)
{
    if (index < 0) return;
    const QString mode = mRenderModeBox->itemData(index).toString();
    mNativeMode = (mode != QStringLiteral("rgb"));
    VarioQSettings s;
    s.setValue(QStringLiteral("Desktop/DisplayRenderMode"), mode);
    s.sync();
    if (mNativeOverlay) {
        mNativeOverlay->setVisible(mNativeMode);
        if (mNativeMode) {
            mNativeOverlay->raise();
            onRefreshNativeDisplay();
        }
    }
}

void DesktopShellWindow::onRefreshNativeDisplay()
{
    if (!mNativeMode || !mNativeOverlay || !mView) return;
    const QSize logicalSz = logicalScreenSize();
    if (logicalSz.width() <= 0 || logicalSz.height() <= 0) return;
    QImage logical(logicalSz, QImage::Format_RGB32);
    mScreen.render(&logical);
    const bool rbw = (DisplayPanel::configuredPanel() == DisplayPanelType::Rbw);
    const float neutral = DisplayPanel::configuredNeutralWhite();
    if (mSt7306.convertFrame(logical, rbw, mLandscape, false, neutral)) {
        mNativeOverlay->setPixmap(QPixmap::fromImage(
            mSt7306.decodedImage().scaled(mNativeOverlay->size(), Qt::IgnoreAspectRatio, Qt::FastTransformation)));
    }
}

void DesktopShellWindow::onToggleOrientation()
{
    VarioQSettings s;
    s.setValue(QStringLiteral("ApplicationManager/landscapeMode"), !mLandscape);
    s.sync();
    requestControlledRestart();
}

void DesktopShellWindow::onToggleTheme()
{
    VarioQSettings s;
    const bool next = !mDarkTheme;
    s.setValue(DarkThemeKey, next);
    s.sync();
    applyTheme(next);
}

void DesktopShellWindow::onPlayPause()
{
    auto &raw = DesktopRawFeed::instance();
    if (raw.requested()) {
        if (raw.isPlaying()) raw.pause();
        else raw.start();
        return;
    }
    if (!mIgc) return;
    const int st = mIgc->serviceState();
    if (st == 4) mIgc->pause();
    else if (st == 5) mIgc->resume();
    else mIgc->play();
}

void DesktopShellWindow::onStop()
{
    auto &raw = DesktopRawFeed::instance();
    if (raw.requested()) {
        raw.stop();
        return;
    }
    if (mIgc) mIgc->stop();
}

void DesktopShellWindow::onRestart()
{
    auto &raw = DesktopRawFeed::instance();
    if (raw.requested()) {
        raw.restart();
    }
}

void DesktopShellWindow::onSpeedChanged(int index)
{
    auto &raw = DesktopRawFeed::instance();
    if (raw.requested()) {
        raw.setSpeed(mSpeedBox->itemData(index).toDouble());
        return;
    }
    if (mIgc) mIgc->setRate(mSpeedBox->itemData(index).toInt());
}

void DesktopShellWindow::onSeekSliderReleased()
{
    mSliderDragging = false;
    if (mTimelineSlider && DesktopRawFeed::instance().requested()) {
        DesktopRawFeed::instance().seekToMs(qint64(mTimelineSlider->value()) * 1000);
    }
}

static QString fmtHmsMs(qint64 ms)
{
    if (ms < 0) ms = 0;
    const qint64 totalSec = ms / 1000;
    const int hh = int(totalSec / 3600);
    const int mm = int((totalSec % 3600) / 60);
    const int ss = int(totalSec % 60);
    return QString("%1:%2:%3").arg(hh, 2, 10, QLatin1Char('0'))
                              .arg(mm, 2, 10, QLatin1Char('0'))
                              .arg(ss, 2, 10, QLatin1Char('0'));
}

void DesktopShellWindow::onPollStatus()
{
    const QString uiName = DynamicUi::uiFile();
    if (mProfileBox && mProfileBox->currentData().toString() != uiName) {
        refreshProfiles();
    }
    const QString panelName = DisplayPanel::configuredPanel() == DisplayPanelType::Rbw ? QStringLiteral("RBW") : QStringLiteral("Mono");
    auto &raw = DesktopRawFeed::instance();
    if (raw.requested()) {
        const auto &clk = DesktopSimClock::instance();
        mPlayBtn->setText(raw.isPlaying() ? QStringLiteral("Pause RAW") : (clk.isActive() ? QStringLiteral("Resume RAW") : QStringLiteral("Play RAW")));
        if (mTimelineSlider && !mSliderDragging) {
            const QSignalBlocker b(mTimelineSlider);
            mTimelineSlider->setMaximum(int(raw.totalDurationMs() / 1000));
            mTimelineSlider->setValue(int(raw.currentRelMs() / 1000));
        }
        if (mTimelineLabel) {
            const QString utcDisp = clk.currentDateTimeUtc().isValid()
                ? clk.currentDateTimeUtc().toString(QStringLiteral("yyyy-MM-dd HH:mm:ss"))
                : QStringLiteral("--:--:--");
            mTimelineLabel->setText(QString("UTC %1 | Rec %2 / %3 | Eff %4x")
                .arg(utcDisp, fmtHmsMs(raw.currentRelMs()), fmtHmsMs(raw.totalDurationMs()))
                .arg(clk.effectiveSpeed(), 0, 'f', 1));
        }
        mStatusLabel->setText(QString("UI: %1 | %2 | %3 | RAW %4: line %5 (%6x)")
            .arg(uiName, panelName, mLandscape ? "Landscape 400x300" : "Portrait 300x400",
                 QFileInfo(raw.sourceFile()).fileName())
            .arg(raw.currentLine())
            .arg(raw.speed(), 0, 'g', 3));
    } else if (mIgc) {
        const int st = mIgc->serviceState();
        mPlayBtn->setText(st == 4 ? QStringLiteral("Pause IGC") : QStringLiteral("Play IGC"));
        mStatusLabel->setText(QString("UI: %1 | %2 | %3 | IGC %4: %5 ms / %6 obs (%7x)")
            .arg(uiName, panelName, mLandscape ? "Landscape 400x300" : "Portrait 300x400",
                 QFileInfo(mIgc->currentFile()).fileName())
            .arg(mIgc->committedTimeMs()).arg(mIgc->committedCount()).arg(mIgc->rate()));
    } else {
        mStatusLabel->setText(QString("UI: %1 | %2 | %3 | Q/W/E/R short, A/S/D/F long, or click red buttons")
            .arg(uiName, panelName, mLandscape ? "Landscape 400x300" : "Portrait 300x400"));
    }
}
