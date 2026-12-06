#ifndef DESKTOPRAWFEED_H
#define DESKTOPRAWFEED_H
#if !defined(VARIOQT_DESKTOP) || defined(__arm__) || defined(__aarch64__)
#error DesktopRawFeed requires the native Desktop build
#endif

#include <QDateTime>
#include <QElapsedTimer>
#include <QFile>
#include <QLocalServer>
#include <QObject>
#include <QPointer>
#include <QTimer>
#include <QVector>

class QLocalSocket;

struct RawIndexEntry {
    qint64 byteOffset = 0;
    qint64 lineNumber = 0;
    qint64 relMs = 0;
    QDateTime utc;
    QString utcStr;
};

class DesktopRawFeed : public QObject {
    Q_OBJECT
public:
    static DesktopRawFeed &instance();
    bool configureFromArgs(const QStringList &args);
    bool requested() const { return mRequested; }
    bool isPlaying() const { return mPlaying; }
    qint64 currentLine() const { return mLineNumber; }
    qint64 currentRelMs() const { return mCurrentRelMs; }
    qint64 totalDurationMs() const { return mTotalDurationMs; }
    double speed() const { return mSpeed; }
    QString sourceFile() const { return mFilePath; }
    QString lastUtc() const { return mLastUtc; }

public slots:
    void start();
    void pause();
    void stop();
    void restart();
    void setSpeed(double speed);
    void seekToMs(qint64 targetMs);

private slots:
    void onNewConnection();
    void onTick();

private:
    explicit DesktopRawFeed(QObject *parent = nullptr);
    ~DesktopRawFeed() override;

    bool buildIndex();
    int findIndexForMs(qint64 ms) const;
    int findIndexForLine(qint64 line) const;
    bool readNextBatch(QByteArray &batchOut, qint64 &relMsOut, QDateTime &utcOut, QString &utcStrOut);
    void resetSimulationState();

    QLocalServer mServer;
    QPointer<QLocalSocket> mClient;
    QFile mFile;
    QTimer mTimer;
    QString mFilePath;
    QString mSocketPath;
    QString mLastUtc;
    QVector<RawIndexEntry> mIndex;
    qint64 mStartLine = 0;
    qint64 mStartRelMs = 0;
    qint64 mLineNumber = 0;
    qint64 mCurrentRelMs = 0;
    qint64 mTotalDurationMs = 0;
    QDateTime mFirstUtc;
    QDateTime mLastParsedUtc;
    double mSpeed = 1.0;
    qint64 mAnchorSimMs = 0;
    QElapsedTimer mAnchorHost;
    bool mRequested = false;
    bool mPlaying = false;
};

#endif // DESKTOPRAWFEED_H
