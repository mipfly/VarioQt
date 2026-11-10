#ifndef DESKTOPIGC_H
#define DESKTOPIGC_H
#if !defined(VARIOQT_DESKTOP) || !defined(VARIOQT_DESKTOP_IGC) || defined(__arm__) || defined(__aarch64__)
#error Desktop IGC development integration requires the native Desktop project
#endif
#include <QObject>
#include <QStringList>
#include <QTimer>
#include <QJsonArray>
#include <QJsonObject>
class mainui;
class ReplayService;
class QDialog;
class QLabel;
class QComboBox;
// Immutable startup choice, before any source/physical worker is constructed.
// This is not a production recording-status provider or OneX entry policy.
class DesktopIgc : public QObject {
public:
    static bool configure(const QStringList &arguments);
    static bool requested();
    static bool entryAllowed();
    explicit DesktopIgc(mainui &window, QObject *parent);
    ~DesktopIgc() override;
private:
    void poll();
    void capture(int index, int page);
    void saveState(const QString &label);
    bool load();
    QJsonObject modelState() const;
    void verifyStopped();
    void finish();
    mainui &mWindow;
    ReplayService *mService;
    QDialog *mControls;
    QLabel *mStatus;
    QComboBox *mSpeed;
    QTimer mPoll;
    QJsonArray mEvidence;
    bool mCapturing=false, mFinished=false;
    int mCheckpoint=0, mCycle=0;
    bool mStoppingValidation=false;
    QJsonObject mPausedModel;
    qint64 mPausedTime=-1;
    int mPausedCount=0;
};
#endif
