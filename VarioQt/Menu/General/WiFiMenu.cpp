/*
VarioQt
Copyright (C) 2019  SC TechSwarm SRL

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

#include "WiFiMenu.h"

#include <QApplication>
#include <QDebug>

#include "Connectivity/ConnectivityManager.h"
#include "MenuDialog.h"
#include "Ui/ChooseInput.h"
#include "Ui/TextInput.h"
#include "Ui/Warning.h"

enum
{
    WiFiDeviceMenuUpdate,
    WiFiDeviceMenuRadio,
    WiFiDeviceMenuBack,
    WiFiDeviceMenuFirstNetwork
};

namespace {

/* Scanning and connecting block for seconds at a time. This puts a message on
   screen for as long as it is in scope, so the device does not look wedged.
   GPIO is ignored: a button press must not dismiss it mid-operation. */
class BusyMessage
{
public:
    BusyMessage(const QString &caption, const QString &message)
    {
        mWarning = new Warning();
        mWarning->setCaption(caption);
        mWarning->setMessage(message);
        mWarning->setTimeout(0);        // no auto-close: the scope owns it
        mWarning->setIgnoreGpio(true);
        mWarning->show();
        QApplication::processEvents();  // paint it before we block
    }

    ~BusyMessage()
    {
        mWarning->close();
        delete mWarning;
    }

private:
    Warning *mWarning;
};

} // namespace

WiFiDeviceMenu::WiFiDeviceMenu(MenuListModel *parentMenu, QObject *parent)
    : MenuListModel(parentMenu, parent)
{
    mAdapterAvailable = mWiFi.adapterAvailable();
    mRadioEnabled     = mWiFi.radioEnabled();
}

WiFiDeviceMenu::~WiFiDeviceMenu()
{

}

int WiFiDeviceMenu::rowCount(const QModelIndex &parent) const
{
    Q_UNUSED ( parent )
    return WiFiDeviceMenuFirstNetwork + mNetworks.size();
}

const Ssid *WiFiDeviceMenu::networkAt(int index) const
{
    const int network = index - WiFiDeviceMenuFirstNetwork;
    if (network < 0 || network >= mNetworks.size())
        return nullptr;

    return &mNetworks[network];
}

const QString WiFiDeviceMenu::captionForIndex(int index) const
{
    switch (index) {
    case WiFiDeviceMenuUpdate:
        return QString(tr("WiFi search"));
    case WiFiDeviceMenuRadio:
        return mRadioEnabled ? QString(tr("Radio - On")) : QString(tr("Radio - Off"));
    case WiFiDeviceMenuBack:
        return QString(tr("Back"));
    }

    const Ssid *network = networkAt(index);
    if (network == nullptr)
        return QString();

    // Mark the active network so it is visible without scrolling onto its row.
    if (network->isConnected())
        return network->getName() + QString(" *");

    return network->getName();
}

void WiFiDeviceMenu::before(MenuDialog &menuDialog)
{
    Q_UNUSED ( menuDialog )

    // Entering the menu reads NetworkManager's cached list, which is instant.
    // "WiFi search" is there for when the user wants the adapter to sweep again.
    refresh(false);

    /* Nothing cached — normally only right after boot, before the adapter has
       swept once. Sweeping here is the difference between the menu being usable
       and looking broken, so it is worth the wait as long as it is visible.
       Skip it when the radio is off: it would just block on an empty sweep. */
    if (mNetworks.isEmpty() && mAdapterAvailable && mRadioEnabled) {
        BusyMessage busy(tr("WiFi"), tr("Scanning..."));
        refresh(true);
    }
}

MenuListModel::MenuType WiFiDeviceMenu::typeForIndex(int index) const
{
    switch (index) {
        case WiFiDeviceMenuBack:
            return Back;
        default:
            return Choice;
    }
}

const QString WiFiDeviceMenu::descAtIndex(int index) const
{
    switch (index) {
    case WiFiDeviceMenuUpdate:
        if (!mAdapterAvailable)
            return QString(tr("No WiFi adapter available"));
        if (!mRadioEnabled)
            return QString(tr("WiFi radio is off"));
        return QString(tr("Rescan WiFi networks"));
    case WiFiDeviceMenuRadio:
        return mRadioEnabled
               ? QString(tr("Turn the WiFi radio off to save power"))
               : QString(tr("Turn the WiFi radio back on"));
    case WiFiDeviceMenuBack:
        return QString(tr("Back"));
    }

    const Ssid *network = networkAt(index);
    if (network == nullptr)
        return QString();

    QString desc = tr("%1  ch%2  %3%")
                   .arg(network->getSecurity())
                   .arg(network->getChannel())
                   .arg(network->getSignal());

    QString status;
    if (network->isConnected())
        status = tr("Connected");
    else if (network->isSaved())
        status = tr("Password saved");
    else if (network->isProtected())
        status = tr("Needs password");

    if (!status.isEmpty())
        desc += "\n" + status;

    return desc;
}

void WiFiDeviceMenu::execAtIndex(int index, MenuDialog &menuDialog)
{
    switch (index) {
    case WiFiDeviceMenuUpdate:
    {
        if (!mAdapterAvailable) {
            Warning::showWarning(tr("WiFi"), tr("No adapter"));
            return;
        }
        if (!mRadioEnabled) {
            Warning::showWarning(tr("WiFi"), tr("Radio off"));
            return;
        }

        BusyMessage busy(tr("WiFi"), tr("Scanning..."));
        refresh(true);
        break;
    }
    case WiFiDeviceMenuRadio:
    {
        if (!mAdapterAvailable) {
            Warning::showWarning(tr("WiFi"), tr("No adapter"));
            return;
        }

        const bool turnOn = !mRadioEnabled;
        WiFiManager::Result result;
        {
            BusyMessage busy(tr("WiFi"),
                             turnOn ? tr("Turning on...") : tr("Turning off..."));
            ConnectivityManager::instance().settleWifiStartup();
            result = mWiFi.setRadioEnabled(turnOn);
            if (result.ok)
                ConnectivityManager::instance().wifiRadioChosen();
            mRadioEnabled = mWiFi.radioEnabled();
        }

        // Coming back on, sweep so networks appear; going off, drop the stale list.
        if (mRadioEnabled) {
            BusyMessage busy(tr("WiFi"), tr("Scanning..."));
            refresh(true);
        } else {
            refresh(false);
        }

        report(result);
        break;
    }
    case WiFiDeviceMenuBack:
        return;
    default:
    {
        const Ssid *network = networkAt(index);
        if (network == nullptr)
            return;

        // Every action below rescans, which rebuilds mNetworks — so work off a
        // copy rather than a pointer into the list we are about to replace.
        chooseAction(Ssid(*network));
        break;
    }
    }

    // refresh() reset the model, which drops the view's selection; put the
    // cursor back where the user left it.
    menuDialog.selectIndex(qMin(index, rowCount(QModelIndex()) - 1));
}

MenuListModel* WiFiDeviceMenu::modelForIndex(int index)
{
    Q_UNUSED ( index )
    return nullptr;
}

void WiFiDeviceMenu::refresh(bool rescan)
{
    beginResetModel();
    mNetworks = mAdapterAvailable ? mWiFi.scan(rescan) : QList<Ssid>();
    endResetModel();
}

/* What a network offers depends on how much we already know about it: an open
   one just connects, a remembered one connects without asking, and only a new
   protected one has to go to the keyboard. */
void WiFiDeviceMenu::chooseAction(const Ssid &network)
{
    if (!network.isConnected() && !network.isProtected()) {
        connectTo(network, false);
        return;
    }

    if (!network.isConnected() && !network.isSaved()) {
        connectTo(network, true);
        return;
    }

    ChooseInput *ci = new ChooseInput;
    ci->setCaption(network.getName());

    if (network.isConnected()) {
        ci->setValue(tr("Connected"));
        ci->setChouse1(tr("Discon."));
        ci->setChouse2(network.isSaved() ? tr("Forget") : QString());
        ci->setChouse3(QString());
    } else {
        ci->setValue(tr("Saved"));
        ci->setChouse1(tr("Connect"));
        ci->setChouse2(tr("New pass"));
        ci->setChouse3(tr("Forget"));
    }

    ci->exec();

    const int selected = ci->choice();
    delete ci;

    if (network.isConnected()) {
        if (selected == 1)
            disconnectFrom(network);
        else if (selected == 2 && network.isSaved())
            forget(network);
        return;
    }

    switch (selected) {
    case 1:
        connectTo(network, false);
        break;
    case 2:
        connectTo(network, true);
        break;
    case 3:
        forget(network);
        break;
    default:
        break;      // long press cancels
    }
}

void WiFiDeviceMenu::connectTo(const Ssid &network, bool askForNewPassword)
{
    QString password;

    const bool needPassword = network.isProtected()
                              && (askForNewPassword || !network.isSaved());

    if (needPassword && !askForPassword(network, password))
        return;

    WiFiManager::Result result;
    {
        BusyMessage busy(tr("WiFi"), tr("Connecting..."));

        // A remembered network connects on its stored secret; anything else — a
        // password just typed, or an open network — connects explicitly.
        result = (!needPassword && network.isSaved())
                 ? mWiFi.connectSaved(network.getName())
                 : mWiFi.connectWithPassword(network.getName(), password);
    }

    refresh(false);
    report(result);
}

void WiFiDeviceMenu::disconnectFrom(const Ssid &network)
{
    WiFiManager::Result result;
    {
        BusyMessage busy(tr("WiFi"), tr("Disconnecting..."));
        result = mWiFi.disconnect(network.getName());
    }

    refresh(false);
    report(result);
}

void WiFiDeviceMenu::forget(const Ssid &network)
{
    const WiFiManager::Result result = mWiFi.forget(network.getName());

    refresh(false);
    report(result);
}

/* Returns false when the user backed out — now an explicit signal from the
   editor (ESC, or back on an empty field) rather than being inferred from an
   empty string, which used to make an accidental erase look like a cancel. An
   empty password is still refused: it is never a valid secret for a protected
   network anyway. */
bool WiFiDeviceMenu::askForPassword(const Ssid &network, QString &password) const
{
    TextInput *ti = new TextInput;
    ti->setCaption(network.getName());
    ti->setAllPrintAscii();
    ti->exec();

    const bool accepted = ti->accepted();
    password = ti->value();
    delete ti;

    return accepted && !password.isEmpty();
}

void WiFiDeviceMenu::report(const WiFiManager::Result &result)
{
    Warning::showWarning(tr("WiFi"), result.message);
}
