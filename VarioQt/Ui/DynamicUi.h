#ifndef DYNAMICUI_H
#define DYNAMICUI_H

#include <QObject>
#include <QList>
#include "Ui/BasicUiElement.h"

class DynamicUi : public QObject
{
    Q_OBJECT
public:
    enum class SpecialPages{GpsStatusPage = 100,TaskStatusPage};
    explicit DynamicUi(QWidget *parentWidget, QObject *parent = nullptr);
    int actualPage() const;
    void setActualPage(int actualPage);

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
    bool mHeadScanned = false;
    int mActualPage = 1;
    bool mFunctionSet = false;

    int mPageBeforeAutoChange;
    bool mReturnToPageBefore = false;

    BasicUiElement* taskPlot=nullptr;
    BasicUiElement* trianglePlot=nullptr;

    QString mOldUi = "";
    bool mFocusable = false;
    // True when the focusable element on the current page is an airspace plot.
    // For it, Enter (btn 4) toggles focus/zoom mode and the F key (btn 1) opens
    // the airspace menu — see keyEnter()/keyF().
    bool mAirspaceFocusable = false;

    void hideElements();
    void scanHead();

    void removeFocusFromElements();
    void focusElement();
    void showElement(QString type, int x, int y, int width, int height, int zoom, QString title, bool border, int size, QString unit, int hideUnit, QString extra1, QString extra2);
signals:
    void focus();
    void unFocus();
    void shortPressed(int button);
    void longPressed(int button);
    void showNavMenu(BasicUiElement* taskPlot);
    void showFAIMenu(BasicUiElement* trianglePlot);
    void showAirspaceMenu();

public slots:
    void activateTermal();
    void deactivateTermal();
};

#endif // DYNAMICUI_H
