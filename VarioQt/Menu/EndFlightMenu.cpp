#include "Menu/EndFlightMenu.h"
#include "MenuDialog.h"

EndFlightMenu::EndFlightMenu(MenuListModel *parentMenu, QObject *parent)
    : MenuListModel(parentMenu, parent)
{
}

int EndFlightMenu::rowCount(const QModelIndex &parent) const
{
    Q_UNUSED(parent)
    return 3;
}

const QString EndFlightMenu::captionForIndex(int index) const
{
    switch (index) {
    case TitleRow:
        return tr("END FLIGHT");
    case CancelRow:
        return tr("Cancel");
    case EndFlightRow:
        return tr("End Flight");
    default:
        return QString();
    }
}

MenuListModel::MenuType EndFlightMenu::typeForIndex(int index) const
{
    switch (index) {
    case TitleRow:
        return Caption;
    case CancelRow:
    case EndFlightRow:
        return Choice;
    default:
        return Caption;
    }
}

void EndFlightMenu::execAtIndex(int index, MenuDialog &menuDialog)
{
    if (index == EndFlightRow) {
        menuDialog.hide();
        emit confirmed();
    } else if (index == CancelRow) {
        menuDialog.hide();
        emit cancelled();
    }
}

const QString EndFlightMenu::descAtIndex(int index) const
{
    Q_UNUSED(index)
    return tr("End current flight?");
}
