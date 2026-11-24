#ifndef APPLICATIONMANAGER_H
#define APPLICATIONMANAGER_H

#include <QObject>
#include <QTranslator>

#include "TermalCenteringUiSettings.h"
#include "LoggingSettings.h"
#include "ObexProcessor.h"

class ApplicationManager : public QObject
{
    Q_OBJECT
    explicit ApplicationManager(QObject *parent = nullptr);
    virtual ~ApplicationManager() {}
    QList<QWidget *> mOrderedWindgetList;
    bool mTtyMode = false;
    bool mLandscapeMode = true;

public:
    static ApplicationManager & instance()
    {
        static ApplicationManager instance;
        return instance;
    }
    static void init();
    static QString menuFontName();
    static int menuFontSize();
    static void setMenuFontSize(int size);
    static QList<int> menuFontSizes();

    QTranslator translator;

    void setLanguage(QString language);

    void pushNewWidget(QWidget *wdg);
    void deleteWidget(QWidget *wdg);
    QWidget *getLastWidget();
    bool isActiveWidget(QWidget *wdg);
    bool getTtyMode() const;
    void setTtyMode(bool ttyMode);

    /* Shows the satellite view on the main screen. Lives here because the menu
       has no handle on the main window, the same reason updateOrientation()
       walks the widget list. */
    void showGpsStatusPage();

    TermalCenteringUiSettings termalCenteringUiSettings;
    LoggingSettings loggingSettings;
    ObexProcessor obexProcessor;

    int getUpButton();
    int getDownButton();
    bool landscapeMode() const;
    void setLandscapeMode(bool newLandscapeMode);

signals:
    void activeWidgetChanged();

public slots:
};

#endif // APPLICATIONMANAGER_H
