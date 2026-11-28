#ifndef MAGICBOX_H
#define MAGICBOX_H

#include <QElapsedTimer>
#include <QWidget>
#include <memory>

#include "Ui/Utils/UiElementDescriptor.h"
#include "Ui/BasicUiElement.h"
#include "Ui/Utils/BoxColourFlags.h"
#include "Ui/Utils/BoxColourScheme.h"
#include "Ui/Utils/NumericTrigger.h"
class BoxTypographyRenderer;
struct LocalChamfer;

class MagicBox : public BasicUiElement
{
    Q_OBJECT
public:
    explicit MagicBox(UiElementDescriptor uiDescriptor, QWidget *parent = nullptr);
    explicit MagicBox(QWidget *parent = nullptr);
    ~MagicBox() override;
    void setTypography(UiElementDescriptor::NumericFont font, UiElementDescriptor::ValueLayout layout);

    bool border() const;
    void setBorder(bool border);

    QString caption() const;
    void setCaption(const QString &caption);

    int width() const;
    void setWidth(int width);

    int height() const;
    void setHeight(int height);

    void setUnit(const QString &unit);

    void setValue(const QString &value);

    void setHideUnit(bool hideUnit);

    void setValueHeight(int valueHeight);

    void setUnitHeight(int unitHeight);

protected:
    // Positive classification: called only by numeric base/glide constructors.
    void enableNumericTypography();
    std::unique_ptr<BoxTypographyRenderer> mTypography;
    void watchFlightSourceInvalidation();
    // M7D numeric trigger input: the typed value in the display unit, before
    // formatting. Call it right before the matching setValue(); a setValue()
    // without it (e.g. "--") counts as an invalid value.
    void setNumericState(double value, bool valid = true);
    UiElementDescriptor mUiElementDescriptor;
    QString mValue;

    virtual void paintEvent(QPaintEvent *event) Q_DECL_OVERRIDE;

private:
    void paintLegacy(QPaintEvent *event);
    void paintCenteredDecoration(QPainter &painter);
    const BoxColourFlags &colourFlags();
    BoxColourScheme colourScheme();
    void drawBorder(QPainter &painter, int W, int H, const QVector<LocalChamfer> &lc);
    void drawValueTypography(QPainter &painter, const QColor &ink);
    bool mTypographyWarned = false;
    // extra2 colour flags (BRW wc/rc/ww), cached per extra2 value.
    BoxColourFlags mColourFlags;
    QString mColourFlagsSource;
    bool mColourFlagsParsed = false;
    NumericTrigger::State mTrigger;
    QElapsedTimer mTriggerClock;
    bool mNumericStatePending = false;

signals:

public slots:
};

#endif // MAGICBOX_H
