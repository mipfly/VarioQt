#ifndef ENDFLIGHTMENU_H
#define ENDFLIGHTMENU_H

#include "MenuListModel.h"

class EndFlightMenu : public MenuListModel
{
    Q_OBJECT
public:
    explicit EndFlightMenu(MenuListModel *parentMenu = nullptr,
                           QObject *parent = Q_NULLPTR);

    int rowCount(const QModelIndex &parent) const Q_DECL_OVERRIDE;
    MenuType typeForIndex(int index) const Q_DECL_OVERRIDE;
    void execAtIndex(int index, MenuDialog &menuDialog) Q_DECL_OVERRIDE;
    const QString descAtIndex(int index) const Q_DECL_OVERRIDE;

    enum Row {
        TitleRow = 0,
        CancelRow = 1,
        EndFlightRow = 2
    };

signals:
    void confirmed();
    void cancelled();

protected:
    const QString captionForIndex(int index) const Q_DECL_OVERRIDE;
};

#endif // ENDFLIGHTMENU_H
