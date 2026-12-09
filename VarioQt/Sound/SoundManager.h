#ifndef SOUNDMANAGER_H
#define SOUNDMANAGER_H

#include <QTimer>
#include <QObject>
#include <QString>

#include "VarioSound.h"
#include <memory>
class FlightDataRouter;


class SoundManager : public QObject
{
    Q_OBJECT
public:
    virtual ~SoundManager();

    /// Static getter
    static SoundManager & instance()
    {
        static SoundManager instance;
        return instance;
    }

    // Binds the platform's DEMO audio adapter; a platform without DEMO binds nothing.
    bool bindDemoAudio(FlightDataRouter &router);
    int volumePercentage() const;
    void setVolumePercentage(int volumePercentage);

    bool square() const;
    void setSquare(bool square);

    QString configFile() const;
    void setConfigFile(const QString &configFile);

    bool silentOnGround() const;
    void setSilentOnGround(bool silentOnGround);

    float tasCompensation() const;
    void setTasCompensation(float tasCompensation);

    void playFile(QString filename);
    void playFlightFile(QString filename, FlightWarningToken producer);
    bool requestReplayAudioQuiescence(quint64 request);
    AudioQuiescence replayAudioQuiescence();
    bool releaseReplayAudioQuiescence(quint64 request);

    int sinkCmpsOverride() const;
    void setSinkCmpsOverride(int newSinkCmpsOverride);

    int climbCmpsOverride() const;
    void setClimbCmpsOverride(int newClimbCmpsOverride);

private:
    explicit SoundManager(QObject *parent = nullptr);
    VarioSound mVarioSound;
    std::unique_ptr<QObject> mDemoAudio;


    const QString mConfigFilePath;

    //settings values
    int mVolumePercentage;
    bool mSquare;
    QString mConfigFile;
    bool mSilentOnGround;
    float mTasCompensation;
    int mSinkCmpsOverride;
    int mClimbCmpsOverride;

    bool mTesting;
    int mTestCmps;
    bool mFlying = false;

    void doSilentOrFlyingChanged();

signals:

public slots:
    void takeOff();
    void land();
    void setTas(float tasKmh);
    void setCmps(int cmps);
};

#endif // SOUNDMANAGER_H
