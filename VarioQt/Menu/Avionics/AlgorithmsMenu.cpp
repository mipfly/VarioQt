#include "AlgorithmsMenu.h"

#include "WindMenu.h"
#include "TermalingDetectMenu.h"
#include "Avionics/VarioAverageManager.h"
#include "Avionics/GlideManager.h"
#include "Ui/NumericInput.h"

AlgorithmsMenu::AlgorithmsMenu(MenuListModel *parentMenu, QObject *parent) : MenuListModel(parentMenu, parent)
{

}

int AlgorithmsMenu::rowCount(const QModelIndex &parent) const
{
    Q_UNUSED ( parent )
    return 5;
}

const QString AlgorithmsMenu::captionForIndex(int index) const
{
    Q_UNUSED ( index )
    switch (index) {
    case Wind:
        return QString(tr("Wind"));
    case TermalingDetect:
        return QString(tr("Termaling"));
    case VarioAverage:
        return QString(tr("Vario Avg. sec"))+"-"+QString::number(VarioAverageManager::instance().averageSeconds());
    case GlideAverage:
        return QString(tr("Glide Avg. sec"))+"-"+QString::number(GlideManager::instance().averageSeconds());
    case MenuBack:
        return QString(tr("Back"));

        break;
    default:
        return QString();
        break;
    }
}

MenuListModel::MenuType AlgorithmsMenu::typeForIndex(int index) const
{
    switch (index) {
    case MenuBack:
        return Back;
    case GlideAverage:
    case VarioAverage:
        return Choice;
        break;
    default:
        return List;
        break;
    }
}

void AlgorithmsMenu::before(MenuDialog &menuDialog)
{
    Q_UNUSED ( menuDialog )
}

void AlgorithmsMenu::execAtIndex(int index, MenuDialog &menuDialog)
{
    Q_UNUSED ( menuDialog )
    switch (index) {
    case VarioAverage:
    {
        NumericInput *ni = new NumericInput;

        ni->setValue(VarioAverageManager::instance().averageSeconds());
        ni->setStep(1);
        ni->setMax(60);
        ni->setMin(1);
        ni->setPrecision(0);
        ni->setCaption(tr("Vario Avg. sec"));
        ni->move(240/2 - ni->width()/2,320/2 - ni->height()/2);
        ni->exec();
        VarioAverageManager::instance().setAverageSeconds(ni->value());
        delete ni;
        break;
    }
    case GlideAverage:
    {
        NumericInput *ni = new NumericInput;

        ni->setValue(GlideManager::instance().averageSeconds());
        ni->setStep(1);
        ni->setMax(120);
        ni->setMin(1);
        ni->setPrecision(0);
        ni->setCaption(tr("Glide Avg. sec"));
        ni->move(240/2 - ni->width()/2,320/2 - ni->height()/2);
        ni->exec();
        GlideManager::instance().setAverageSeconds(ni->value());
        delete ni;
        break;
    }
    default:
        break;
    }
    emit dataChanged(QModelIndex(),QModelIndex());
}

MenuListModel *AlgorithmsMenu::modelForIndex(int index)
{
    switch (index) {
    case Wind:
        return new WindMenu(this);
    case TermalingDetect:
        return new TermalingDetectMenu(this);
        break;
    default:
        return nullptr;
        break;
    }
    return nullptr;
}

const QString AlgorithmsMenu::descAtIndex(int index) const
{
    switch(index) {
    case TermalingDetect:
        return QString(tr("Set termaling detect algorithm parameters. If enabled, this module will automatically switch page to termal assystant when termaling is detected"));
    case Wind:
        return QString(tr("Set wind algorithm parameters. Correct wind determination has a crucial impact on task data"));
    case VarioAverage:
        return QString(tr("Set average time in seconds for average climb. This setting also affects min and max values of the day"));
    case GlideAverage:
        return QString(tr("Set average time in seconds for average glide"));
    default:
        return QString();
    }
}
