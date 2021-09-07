#ifndef MIXERSELECTMENU_H
#define MIXERSELECTMENU_H

#include "MenuListModel.h"
#include "Connectivity/AccountConnectionManager.h"
#include "Connectivity/Updater.h"

class MixerSelectMenu : public MenuListModel
{
    Q_OBJECT
public:
    MixerSelectMenu(MenuListModel *parentMenu = nullptr,
             QObject *parent = Q_NULLPTR);

    int rowCount(const QModelIndex &parent) const Q_DECL_OVERRIDE;
    MenuType typeForIndex(int index) const Q_DECL_OVERRIDE;
    void before(MenuDialog &menuDialog) Q_DECL_OVERRIDE;

    void execAtIndex(int index, MenuDialog &menuDialog) Q_DECL_OVERRIDE;
    MenuListModel* modelForIndex(int index) Q_DECL_OVERRIDE;

    const QString descAtIndex(int index) const Q_DECL_OVERRIDE;

protected:
    const QString captionForIndex(int index) const Q_DECL_OVERRIDE;

    AccountConnectionManager mAccountConnectionManager;
    Updater mUpdater;
    QStringList mMixers;
    int mGeneralMenuAction = 0;
    int mMarquee = 0;
    QTimer mTimer;

    enum MixerMenuSelectActions
    {
        MixerMenuSelectActionNothing,
        MixerMenuSelectActionGet,
        MixerMenuSelectActionConnect
    };

private slots:
    void internetAvailable(bool connected);
    void updateGrabResult(bool success);
    void updateTimerEvent();
};

#endif // MIXERSELECTMENU_H
