#include "MenuListModel.h"

#include <QtDebug>

MenuListModel::MenuListModel(MenuListModel *parentMenu, QObject *parent)
    : QAbstractListModel(parent),
      mParentMenu(parentMenu)
{

}

QVariant MenuListModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid())
        return QVariant();

    if (role == Qt::TextAlignmentRole) {
        return int(Qt::AlignCenter | Qt::AlignHCenter);
    } else if (role == Qt::DisplayRole) {
        return captionForIndex(index.row());
    }
    return QVariant();
}

MenuListModel* MenuListModel::modelForIndex(int index)
{
    Q_UNUSED( index )
    qDebug() << "modelForIndex(int) not implemented in this subclass";
    return nullptr;
}

void MenuListModel::execAtIndex(int index, MenuDialog &menuDialog)
{
    Q_UNUSED( index )
    Q_UNUSED( menuDialog )
    qDebug() << "execAtIndex(int, const MainWindow&) not implemented in this subclass";
}

const QString MenuListModel::descAtIndex(int index) const
{
    Q_UNUSED( index )
    return QString();
}

MenuListModel *MenuListModel::parentMenu() const
{
    return mParentMenu;
}

void MenuListModel::before(MenuDialog &menuDialog)
{
    Q_UNUSED( menuDialog )
    qDebug() << "before(MenuDialog &menuDialog) not implemented in this subclass";
}

int MenuListModel::savedIndex() const
{
    if(mSavedIndex>=rowCount())return rowCount()-1;
    return mSavedIndex;
}

void MenuListModel::rowChanged(const QModelIndex &current, const QModelIndex &previous)
{
    Q_UNUSED( previous )
    mSavedIndex = current.row();
}
