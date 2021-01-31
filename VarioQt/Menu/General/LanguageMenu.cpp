#include "LanguageMenu.h"
#include <QDir>
#include "Ui/Warning.h"
#include "Application/ApplicationManager.h"

LanguageMenu::LanguageMenu(MenuListModel *parentMenu, QObject *parent) : MenuListModel(parentMenu, parent)
{
    QDir dir("languages");
    dir.setFilter(QDir::Files);
    dir.setSorting(QDir::Name);
    languages = dir.entryList();
    //add English as the first language in list
    languages.insert(0,"English");
}

int LanguageMenu::rowCount(const QModelIndex &parent) const
{
    Q_UNUSED ( parent )
    return languages.count()+1;
}

const QString LanguageMenu::captionForIndex(int index) const
{
    if(index < languages.count())
    {
        QString ret = languages[index];
        int lastDotPos = ret.lastIndexOf(QChar('.'));
        if(lastDotPos > 0)
            return ret.left(lastDotPos);
        else
            return ret;

    }
    else
        return QString(tr("Back"));
}

MenuListModel::MenuType LanguageMenu::typeForIndex(int index) const
{
    if (index == languages.count()) {
        return Back;
    }
    return Choice;
}

void LanguageMenu::before(MenuDialog &menuDialog)
{
    Q_UNUSED ( menuDialog )
}

void LanguageMenu::execAtIndex(int index, MenuDialog &menuDialog)
{
    Q_UNUSED ( index )
    Q_UNUSED ( menuDialog )

    if(index < languages.count())
    {
        ApplicationManager::instance().setLanguage(languages[index]);
        Warning::showWarning(tr("INFO"),tr("Language was set"), 1);
    }
}

MenuListModel *LanguageMenu::modelForIndex(int index)
{
    Q_UNUSED ( index )
    return nullptr;
}

const QString LanguageMenu::descAtIndex(int index) const
{
    Q_UNUSED ( index )
    return QString();
}
