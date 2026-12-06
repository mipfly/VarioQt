#ifndef NAVI_H
#define NAVI_H

#include "BasicUiElement.h"
#include <QImage>
#include <QString>
#include <array>
#include <memory>
struct UiElementDescriptor;
#ifdef NAVI_TESTING
#include <QMap>
#endif

// Presentation core; runtime binding is explicit and separately linked.
class Navi : public BasicUiElement
{
    Q_OBJECT
    Q_PROPERTY(QString centerSymbol READ centerSymbol WRITE setCenterSymbol)
    Q_PROPERTY(bool showWindSpeed READ showWindSpeed WRITE setShowWindSpeed)
    Q_PROPERTY(QString windIndicator READ windIndicator WRITE setWindIndicator)
public:
    enum class FixedSize { Px150 = 150, Px175 = 175 };
    enum class WindSpeedUnit { Kmh, Knots, Mph }; // Display config, never Snapshot SI.
    struct Snapshot {
        double track = 0;
        bool trackValid = false;
        double rawWaypoint = 0;
        bool rawWaypointValid = false;
        double optimizedWaypoint = 0;
        bool optimizedWaypointValid = false;
        QString optimizedTarget;
        double lastLift = 0;
        bool lastLiftValid = false;
        double windFrom = 0;
        bool windFromValid = false;
        double windSpeedMps = 0;
        bool windSpeedValid = false;
        quint64 sourceGeneration = 0;
    };
    struct Diagnostics {
        bool fontAvailable = false;
        bool invalidNumericInput = false;
        bool windSpeedOutsideValidatedEnvelope = false;
        bool windSpeedNotRepresentable = false;
        bool windSpeedUnitFallback = false;
        QString windSpeedText; // Empty when unavailable/hidden; bounded numeral or HI.
    };

    explicit Navi(FixedSize size = FixedSize::Px150, QWidget *parent = nullptr);
    ~Navi() override;
    static bool supportsSize(const QSize &size);
    FixedSize fixedSizeSelection() const;
    bool setFixedSizeSelection(FixedSize size); // Invalid enum: false, unchanged.
    static bool supportsCenterSymbol(const QString &symbol);
    QString centerSymbol() const;
    void setCenterSymbol(const QString &symbol); // Invalid value: unchanged.
    // XML windIndicator: "outline" or "pennant". Empty means attribute absent:
    // the original wind-arrow rendering, without the tip wind-speed numeral.
    static bool supportsWindIndicator(const QString &indicator);
    QString windIndicator() const;
    void setWindIndicator(const QString &indicator); // Invalid value: unchanged.
    bool showWindSpeed() const;
    void setShowWindSpeed(bool show);
    WindSpeedUnit windSpeedUnit() const;
    void setWindSpeedUnit(WindSpeedUnit unit, bool preferenceFallback = false);
    void setIndicatorColours(const UiElementDescriptor &descriptor);
    Snapshot snapshot() const;
    void setSnapshot(const Snapshot &snapshot); // Bearings in absolute degrees; speed m/s.
    void resetState(); // Forget history, then re-evaluate the current snapshot.
    Diagnostics diagnostics() const;
    void bindRuntime(); // Opt-in scalar-LIVE B1 binding; no XML registration.

#ifdef NAVI_TESTING
    // Capture the SAME production drawing path; never part of the production API.
    struct TestFrame {
        QImage native, overscan, fullCircle;
        QMap<QString, QImage> layers, candidates;
        std::array<bool, 4> hidden;
        bool aligned;
        int spriteCacheEntries;
    };
    TestFrame captureForTest();
    void restoreHistoryForTest(bool aligned, const QString &target,
                               const std::array<bool, 4> &hidden, quint64 generation);
#endif
protected:
    void paintEvent(QPaintEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
private:
    struct Private;
    std::unique_ptr<Private> d;
};

#endif
