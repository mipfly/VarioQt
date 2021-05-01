#ifndef BASEMENU_H
#define BASEMENU_H

#include "MenuListModel.h"

class RemoteSetupMenu : public MenuListModel
{
    Q_OBJECT
public:
    RemoteSetupMenu(MenuListModel *parentMenu = nullptr,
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
        RemoteMenuKey1,
        RemoteMenuKey2,
        RemoteMenuKey3,
        RemoteMenuLongKey1,
        RemoteMenuLongKey2,
        RemoteMenuLongKey3,
        RemoteMenuBack
    };
    int keyMapIndex = -1;

public slots:
    void remoteKeyCode(int key);
};
#endif // BASEMENU_H
