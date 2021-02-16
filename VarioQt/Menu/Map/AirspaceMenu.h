#ifndef AIRSPACEMENU_H
#define AIRSPACEMENU_H

#include "MenuListModel.h"

class AirspaceMenu : public MenuListModel
{
    Q_OBJECT
public:
    AirspaceMenu(MenuListModel *parentMenu = nullptr,
                 QObject *parent = Q_NULLPTR);
    ~AirspaceMenu();

    int rowCount(const QModelIndex &parent) const Q_DECL_OVERRIDE;
    MenuType typeForIndex(int index) const Q_DECL_OVERRIDE;
    void before(MenuDialog &menuDialog) Q_DECL_OVERRIDE;

    void execAtIndex(int index, MenuDialog &menuDialog) Q_DECL_OVERRIDE;
    MenuListModel* modelForIndex(int index) Q_DECL_OVERRIDE;

    const QString descAtIndex(int index) const Q_DECL_OVERRIDE;

protected:
    const QString captionForIndex(int index) const Q_DECL_OVERRIDE;

private:
    QStringList mAirspaces;
    QStringList mSelectedAirspaces;
};

#endif // AIRSPACEMENU_H
