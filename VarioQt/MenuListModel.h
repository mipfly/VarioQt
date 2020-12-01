#ifndef MENULISTMODEL_H
#define MENULISTMODEL_H

#include <QAbstractListModel>

class MenuDialog;

class MenuListModel : public QAbstractListModel
{
public:
    enum MenuType {Back, List, Choice, Caption};
    explicit MenuListModel(MenuListModel *parentMenu = nullptr, QObject *parent = Q_NULLPTR);

    QVariant data(const QModelIndex &index, int role) const Q_DECL_OVERRIDE;
    virtual MenuType typeForIndex(int index) const = 0;

    virtual MenuListModel *modelForIndex(int index);
    virtual void execAtIndex(int index, MenuDialog &menuDialog);

    MenuListModel* parentMenu() const;

    virtual void before(MenuDialog& menuDialog);

    int savedIndex() const;
    virtual const QString descAtIndex(int index) const;

public slots:
    void rowChanged(const QModelIndex &current, const QModelIndex &previous);

protected:
    virtual const QString captionForIndex(int index) const = 0;

private:
    MenuListModel *mParentMenu;

    int mSavedIndex = 0;
};

#endif // MENULISTMODEL_H
