#ifndef DESKTOPSHELLWINDOW_H
#define DESKTOPSHELLWINDOW_H
#if !defined(VARIOQT_DESKTOP) || defined(__arm__) || defined(__aarch64__)
#error DesktopShellWindow requires the native Desktop build
#endif

#include <QMainWindow>
#include <QTimer>
#include <array>
#include "Desktop/DesktopSt7306Adapter.h"

class mainui;
class DesktopIgc;
class SysGpio;
class QComboBox;
class QGraphicsProxyWidget;
class QGraphicsView;
class QLabel;
class QPushButton;
class QSlider;

class DesktopShellWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit DesktopShellWindow(mainui &screen, const QStringList &cliArgs, QWidget *parent = nullptr);
    ~DesktopShellWindow() override;

    static bool restartRequested();
    static QStringList restartArgs();
    static void clearRestartRequested();

    QPushButton *virtualButton(int buttonNumber) const; // 1..4
    QSize logicalScreenSize() const;
    QRect viewGeometryInShell() const;
    QRectF mappedSceneBoundsInViewport() const;
    void releaseAllButtons();

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;
    void showEvent(QShowEvent *event) override;
    void closeEvent(QCloseEvent *event) override;

private slots:
    void onPlayPause();
    void onStop();
    void onRestart();
    void onSpeedChanged(int index);
    void onSeekSliderReleased();
    void onProfileChanged(int index);
    void onOpenExternalUi();
    void onOpenResources();
    void onPanelChanged(int index);
    void onRenderModeChanged(int index);
    void onRefreshNativeDisplay();
    void onToggleOrientation();
    void onToggleTheme();
    void onPollStatus();

private:
    void setupUi();
    void updateBezelLayout(const QSize &avail);
    void refreshProfiles();
    void applyTheme(bool dark);
    void requestControlledRestart();

    mainui &mScreen;
    QStringList mCliArgs;
    DesktopIgc *mIgc = nullptr;
    std::array<SysGpio *, 4> mPins{{nullptr, nullptr, nullptr, nullptr}};
    std::array<QPushButton *, 4> mButtons{{nullptr, nullptr, nullptr, nullptr}};

    QWidget *mBezelHost = nullptr;
    QLabel *mBgLabel = nullptr;
    QGraphicsView *mView = nullptr;
    QGraphicsProxyWidget *mProxy = nullptr;
    QLabel *mNativeOverlay = nullptr;
    DesktopSt7306Adapter mSt7306;
    bool mNativeMode = true;
    QTimer mNativeRefreshTimer;
    QPixmap mBaseBezel;
    bool mLandscape = false;
    bool mDarkTheme = false;

    QComboBox *mProfileBox = nullptr;
    QComboBox *mPanelBox = nullptr;
    QComboBox *mRenderModeBox = nullptr;
    QPushButton *mOrientBtn = nullptr;
    QPushButton *mThemeBtn = nullptr;
    QPushButton *mPlayBtn = nullptr;
    QPushButton *mStopBtn = nullptr;
    QPushButton *mRestartBtn = nullptr;
    QComboBox *mSpeedBox = nullptr;
    QSlider *mTimelineSlider = nullptr;
    QLabel *mTimelineLabel = nullptr;
    bool mSliderDragging = false;
    QLabel *mStatusLabel = nullptr;
    QTimer mPollTimer;
};

#endif // DESKTOPSHELLWINDOW_H
