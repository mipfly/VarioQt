#ifndef DYNAMICUI_H
#define DYNAMICUI_H

#include <QObject>
#include <QList>
#include <QStringList>
#include <QPointer>
#include "Ui/BasicUiElement.h"
#include "Ui/Utils/UiColorMode.h"
class TermalingDetectorManager;

class DynamicUi : public QObject
{
    Q_OBJECT
public:
    /* Pages that are not in the layout file. Anything at 100 or above is out
       of reach of the next/previous keys, so these are only opened from the
       menu and left again with button 4. */
    enum class SpecialPages{GpsStatusPage = 1000,TaskStatusPage};
    explicit DynamicUi(QWidget *parentWidget, QObject *parent = nullptr);
    int actualPage() const;
    void setActualPage(int actualPage);
    void bindThermalDetector(TermalingDetectorManager &detector);

    void keyNext();
    void keyPrew();
    void keyF();
    void keyEnter();
    void showPage(int pageNumber);
    void showPage(SpecialPages page);
    static QString uiFile();
    static void setUiFile(QString uiFileName);

private:
    QList<BasicUiElement*> mUiElements;
    QWidget *mParent;
    int mVersion;
    int mPages;
    // First page carrying the thermal assistant, found by scanHead(); -1 means
    // this layout has none, so thermaling detection must not change page.
    int mTermalPage = -1;
    UiColorMode mColorMode = UiColorMode::Legacy;
    bool mHeadScanned = false;
    int mActualPage = 1;
    bool mFunctionSet = false;

    int mPageBeforeAutoChange = 1;
    bool mReturnToPageBefore = false;
    QPointer<TermalingDetectorManager> mThermalDetector;
    bool mThermalActive = false;
    bool mManualThermalOverride = false;
    bool mPendingThermalEntry = false;
    bool mPendingThermalReturn = false;
    int mAutomaticThermalPage = -1;
    void cancelAutomaticThermalNavigation();

    // Page to come back to when a special page is closed with button 4.
    int mPageBeforeSpecial = 1;

    BasicUiElement* taskPlot=nullptr;
    BasicUiElement* trianglePlot=nullptr;

    QString mOldUi = "";
    bool mFocusable = false;
    // True when the focusable element on the current page is an airspace plot.
    // For it, Enter (btn 4) toggles focus/zoom mode and the F key (btn 1) opens
    // the airspace menu — see keyEnter()/keyF().
    bool mAirspaceFocusable = false;
    // A zoomable plot other than the airspace one is on this page.
    bool mOtherFocusable = false;
    // Bound invalid-typography diagnostics across repeated page loads.
    int mTypographyWarnings = 0;
    int mColourWarnings = 0;
    int mNaviWarnings = 0;
    unsigned mBatteryWarnings = 0;

    /* Leaves a page that is not in the layout. Returns true when it did. */
    bool closeSpecialPage();

    void hideElements();
    void scanHead();

    void removeFocusFromElements();
    void focusElement();
    void showElement(QString type, int x, int y, int width, int height, int zoom, QString title, bool border, int size, QString unit, int hideUnit, QString extra1, QString extra2,
                     QString numericFont = QStringLiteral("legacy"), QString valueLayout = QStringLiteral("legacy"),
                     QString showWindSpeed = QStringLiteral("false"), bool naviDimensionsParsed = true, QString centerSymbol = QStringLiteral("current"),
                     bool windIndicatorPresent = false, QString windIndicator = QString(),
                     const QStringList &boxColours = QStringList());
signals:
    void focus();
    void unFocus();
    void shortPressed(int button);
    void longPressed(int button);
    void showNavMenu(BasicUiElement* taskPlot);
    void showFAIMenu(BasicUiElement* trianglePlot);
    void showAirspaceMenu();

public slots:
    void clearThermalPageState();
    void reconcileThermalPage();
    void activateTermal();
    void deactivateTermal();

    /* Opened from Connectivity -> GPS status. */
    void activateGpsStatus();
};

#endif // DYNAMICUI_H
