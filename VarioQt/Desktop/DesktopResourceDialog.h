#ifndef DESKTOPRESOURCEDIALOG_H
#define DESKTOPRESOURCEDIALOG_H
#if !defined(VARIOQT_DESKTOP) || defined(__arm__) || defined(__aarch64__)
#error DesktopResourceDialog requires the native Desktop build
#endif

#include <QDialog>
#include "Desktop/DesktopSession.h"

class QComboBox;
class QLabel;
class QLineEdit;
class QSpinBox;

class DesktopResourceDialog : public QDialog {
    Q_OBJECT
public:
    explicit DesktopResourceDialog(const DesktopSessionConfig &initialCfg, QWidget *parent = nullptr);

    DesktopSessionConfig config() const { return mConfig; }
    bool applied() const { return mApplied; }
    bool needsRestart() const { return mNeedsRestart; }

private slots:
    void onValidate();
    void onApply();
    void onLoadSession();
    void onSaveSession();
    void onRestoreLast();
    void onResetSession();

private:
    void loadFromConfig(const DesktopSessionConfig &cfg);
    DesktopSessionConfig buildConfigFromUi() const;
    void addPathRow(const QString &label, QLineEdit *&editOut, const QString &filter, bool isDir, class QFormLayout *form);

    DesktopSessionConfig mInitialConfig;
    DesktopSessionConfig mConfig;
    bool mApplied = false;
    bool mNeedsRestart = false;

    QComboBox *mSourceType = nullptr;
    QLineEdit *mSourcePath = nullptr;
    QSpinBox *mStartLine = nullptr;
    QLineEdit *mUiProfile = nullptr;
    QLineEdit *mMbtiles = nullptr;
    QLineEdit *mHgtDir = nullptr;
    QLineEdit *mAirspace = nullptr;
    QLineEdit *mWaypoints = nullptr;
    QLineEdit *mTask = nullptr;
    QLabel *mStatusLabel = nullptr;
};

#endif // DESKTOPRESOURCEDIALOG_H
