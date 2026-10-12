#ifndef FLIGHTANALYTICSDIALOG_H
#define FLIGHTANALYTICSDIALOG_H

#include <QDialog>
#include <QPointer>
#include <QTimer>
#include <QFont>
#include <QRawFont>
#include <QMap>
#include "Utils/FlightAnalyticsJobService.h"

namespace Ui { class FlightAnalyticsDialog; }

// Standalone offline view. Each show requests a new snapshot; hide retires it.
class FlightAnalyticsDialog : public QDialog
{
    Q_OBJECT
public:
    // Embedded requires a screen-sized parent; hide still retires the snapshot.
    enum class Presentation { Standalone, Embedded };
    explicit FlightAnalyticsDialog(const QString &filename, QWidget *parent = nullptr,
                                   FlightAnalyticsJobService *service = nullptr,
                                   Presentation presentation = Presentation::Standalone);
    ~FlightAnalyticsDialog() override;
    QString metricText(int row) const;
    QString metricLabel(int row) const;
    QStringList contextPages(int row) const;
    QString contextText() const;
    QString statusText() const;
    QRect rowRect(int row) const;
    QRect contentRect() const;
    QRect labelRect(int row) const;
    QRect valueRect(int row) const;
    QRect contextRect() const;
    QRect titleRect() const;
    QRect statusRect() const;
    QRect filenameRect() const;
    QRect infoFooterRect() const;
    QString filenameText() const;
    QFont metricFont() const { return mFont; }
    QFont valueFont() const { return mValueFont; }
    QFont titleFont() const { return mTitleFont; }
    QFont contextFont() const { return mSmallFont; }
    bool bundledFontLoaded() const { return mFontWarning.isEmpty(); }
    bool statusPollingActive() const { return mStatusTimer.isActive(); }
    int selectedMetric() const { return mSelected; }
    int contextPage() const { return mPage; }
public slots:
    void gpioPressed(int button);
    void gpioLongPressed(int button);
    void gpioRepeatedPressed(int button);
protected:
    bool event(QEvent *) override;
    void showEvent(QShowEvent *) override;
    void hideEvent(QHideEvent *) override;
    void closeEvent(QCloseEvent *) override;
    void paintEvent(QPaintEvent *) override;
private:
    const FlightAnalytics::Metric &metric(int row) const;
    void retire();
    void refresh();
    void serviceUnavailable(const QString &reason);
    bool acceptsKeys() const;
    QStringList visibleTokens(const QString &text) const;
    bool contextFits(const QString &text) const;
    QRect inPanel(const QRect &local) const;
    const Presentation mPresentation;
    Ui::FlightAnalyticsDialog *ui;
    const QString mFilename;
    QPointer<FlightAnalyticsJobService> mService;
    FlightAnalyticsJobService::RequestId mRequest = 0;
    FlightAnalytics::Result mResult;
    QString mServiceError;
    QTimer mStatusTimer;
    QFont mFont, mValueFont, mTitleFont, mSmallFont;
    QRawFont mCoverageFont;
    QString mFontWarning;
    mutable QMap<int, QStringList> mContextCache;
    mutable QString mContextStatus;
    bool mRegistered = false, mLandscape = true, mFinished = false;
    int mSelected = 0, mPage = 0;
};
#endif
