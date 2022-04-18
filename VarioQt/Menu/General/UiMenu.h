#ifndef UIMENU_H
#define UIMENU_H

#include "MenuListModel.h"
#include "Connectivity/AccountConnectionManager.h"
#include "Connectivity/Updater.h"
#include "Utils/UiFileList.h"


class UiMenu : public MenuListModel
{
    Q_OBJECT
public:
    UiMenu(MenuListModel *parentMenu = nullptr,
             QObject *parent = Q_NULLPTR);

    int rowCount(const QModelIndex &parent) const Q_DECL_OVERRIDE;
    MenuType typeForIndex(int index) const Q_DECL_OVERRIDE;
    void before(MenuDialog &menuDialog) Q_DECL_OVERRIDE;

    void execAtIndex(int index, MenuDialog &menuDialog) Q_DECL_OVERRIDE;
    MenuListModel* modelForIndex(int index) Q_DECL_OVERRIDE;

    const QString descAtIndex(int index) const Q_DECL_OVERRIDE;

protected:
    const QString captionForIndex(int index) const Q_DECL_OVERRIDE;
    enum
    {
        Rotate,
        GetItem,
        MenuBack
    };

    AccountConnectionManager mAccountConnectionManager;
    Updater mUpdater;
    int mMenuAction = 0;
    int mMarquee = 0;
    QTimer mTimer;

    UiFileList mUiFileList;
    QStringList mUiFileNames;

    enum MenuSelectActions
    {
        MenuSelectActionNothing,
        MenuSelectActionGet,
        MenuSelectActionConnect
    };

private slots:
    void internetAvailable(bool connected);
    void updateGrabResult(bool success);
    void updateTimerEvent();
};

#endif // UIMENU_H
