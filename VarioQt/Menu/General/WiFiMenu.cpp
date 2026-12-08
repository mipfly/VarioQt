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

typedef WifiService::Activity Activity;

WiFiDeviceMenu::WiFiDeviceMenu(MenuListModel *parentMenu, QObject *parent)
    : MenuListModel(parentMenu, parent),
      mWiFi(ConnectivityManager::instance().wifi()),
      mNetworks(mWiFi.state().networks)
{
    // Qt drops these with the menu, so nothing reports to a menu that is gone.
    connect(&mWiFi, &WifiService::changed, this, &WiFiDeviceMenu::stateChanged);
    connect(&mWiFi, &WifiService::finished, this, &WiFiDeviceMenu::operationFinished);

    mPoll.setInterval(PollMs);
    connect(&mPoll, &QTimer::timeout, this, &WiFiDeviceMenu::poll);
}

WiFiDeviceMenu::~WiFiDeviceMenu()
{
    closeBusy();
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
        if (!mWiFi.state().known || mWiFi.activity() == Activity::TurningOn
                                 || mWiFi.activity() == Activity::TurningOff)
            return QString(tr("Radio - ..."));
        return mWiFi.state().radio ? QString(tr("Radio - On")) : QString(tr("Radio - Off"));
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
    mDialog = &menuDialog;

    // The rows are set before the view takes this model.
    mNetworks = mWiFi.state().networks;

    // Read the current state; the answer arrives through stateChanged(). The
    // radio is left as it is.
    mFirstScanDue = true;
    mWiFi.refresh();
    mPoll.start();
}

bool WiFiDeviceMenu::onScreen() const
{
    return mDialog && mDialog->isVisible() && mDialog->currentMenu() == this;
}

void WiFiDeviceMenu::poll()
{
    if (onScreen())
        mWiFi.refresh();
}

void WiFiDeviceMenu::stateChanged()
{
    const QList<Ssid> &fresh = mWiFi.state().networks;

    bool sameRows = fresh.size() == mNetworks.size();
    for (int i = 0; sameRows && i < fresh.size(); ++i)
        sameRows = fresh[i].getName() == mNetworks[i].getName();

    if (sameRows) {
        mNetworks = fresh;   // asterisk, signal and status only
        emit dataChanged(index(0, 0), index(rowCount(QModelIndex()) - 1, 0));
    } else {
        // Keep the cursor on the same row or network across the rebuild.
        int row = savedIndex();
        const Ssid *selected = networkAt(row);
        const QString name = selected ? selected->getName() : QString();

        beginResetModel();
        mNetworks = fresh;
        endResetModel();

        for (int i = 0; !name.isEmpty() && i < mNetworks.size(); ++i) {
            if (mNetworks[i].getName() == name)
                row = WiFiDeviceMenuFirstNetwork + i;
        }
        if (onScreen())
            mDialog->selectIndex(qBound(0, row, rowCount(QModelIndex()) - 1));
    }
    if (onScreen())
        mDialog->checkDescAtLastIndex();

    if (mBusy && mWiFi.activity() == Activity::Scanning)
        mBusy->setMessage(tr("Scanning..."));

    // On entering, sweep once if the radio is on and nothing is cached.
    if (mFirstScanDue && mWiFi.state().known && mWiFi.activity() == Activity::Idle) {
        mFirstScanDue = false;
        if (onScreen() && mWiFi.state().adapter && mWiFi.state().radio && mNetworks.isEmpty())
            started(mWiFi.scan(), tr("Scanning..."));
    }
}

void WiFiDeviceMenu::operationFinished(const QString &message)
{
    closeBusy();
    if (onScreen() && !message.isEmpty())
        warn(message);
}

void WiFiDeviceMenu::showBusy(const QString &message)
{
    closeBusy();

    mBusy = new Warning();
    mBusy->setCaption(tr("WiFi"));
    mBusy->setMessage(message);
    mBusy->setTimeout(120);     // outlasts a connection attempt; deletes itself
    mBusy->show();
}

void WiFiDeviceMenu::closeBusy()
{
    if (!mBusy)
        return;

    mBusy->close();
    mBusy->deleteLater();
    mBusy.clear();
}

void WiFiDeviceMenu::started(bool accepted, const QString &message)
{
    if (accepted)
        showBusy(message);
    else
        warn(tr("Please wait"));
}

void WiFiDeviceMenu::warn(const QString &message)
{
    Warning::showWarning(tr("WiFi"), message);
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
        if (!mWiFi.state().known)
            return QString(tr("No network service"));
        if (!mWiFi.state().adapter)
            return QString(tr("No WiFi adapter available"));
        if (!mWiFi.state().radio)
            return QString(tr("WiFi radio is off"));
        if (mWiFi.activity() == Activity::Scanning)
            return QString(tr("Scanning..."));
        if (mWiFi.scanState() == WifiService::ScanState::Failed)
            return QString(tr("Scan failed"));
        if (mWiFi.scanState() == WifiService::ScanState::Succeeded && mNetworks.isEmpty())
            return QString(tr("No networks"));
        return QString(tr("Rescan WiFi networks"));
    case WiFiDeviceMenuRadio:
        return mWiFi.state().radio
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
    const WifiService::State &state = mWiFi.state();

    if (index == WiFiDeviceMenuBack)
        return;

    if (!state.known) {
        mWiFi.refresh();
        warn(tr("No network service"));
        return;
    }
    if (!state.adapter) {
        warn(tr("No adapter"));
        return;
    }

    switch (index) {
    case WiFiDeviceMenuUpdate:
        if (!state.radio) {
            warn(tr("Radio off"));
            return;
        }
        started(mWiFi.scan(), tr("Scanning..."));
        break;
    case WiFiDeviceMenuRadio:
    {
        // While a switch is under way, choosing the row reverses it.
        const bool turnOn = !(mWiFi.activity() == Activity::TurningOn ||
                              (mWiFi.activity() != Activity::TurningOff && state.radio));
        started(mWiFi.setRadio(turnOn), turnOn ? tr("Turning on...") : tr("Turning off..."));
        break;
    }
    default:
    {
        const Ssid *network = networkAt(index);
        if (network == nullptr)
            return;
        if (mWiFi.activity() != Activity::Idle) {
            warn(tr("Please wait"));
            return;
        }

        // The list can change while a dialog is open, so work off a copy.
        const QPointer<WiFiDeviceMenu> self(this);
        chooseAction(Ssid(*network));
        if (!self)
            return;
        break;
    }
    }

    // A rebuild of the model drops the view's selection; put the cursor back
    // where the user left it.
    menuDialog.selectIndex(qMin(index, rowCount(QModelIndex()) - 1));
}

MenuListModel* WiFiDeviceMenu::modelForIndex(int index)
{
    Q_UNUSED ( index )
    return nullptr;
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

    const QPointer<WiFiDeviceMenu> self(this);
    ci->exec();

    const int selected = ci->choice();
    delete ci;
    if (!self)
        return;

    if (network.isConnected()) {
        if (selected == 1)
            started(mWiFi.disconnectFrom(network.getName()), tr("Disconnecting..."));
        else if (selected == 2 && network.isSaved())
            started(mWiFi.forget(network.getName()), tr("Please wait"));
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
        started(mWiFi.forget(network.getName()), tr("Please wait"));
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

    const QPointer<WiFiDeviceMenu> self(this);
    if (needPassword && !askForPassword(network, password))
        return;
    if (!self)
        return;

    // A remembered network connects on its stored secret; anything else — a
    // password just typed, or an open network — connects explicitly.
    started((!needPassword && network.isSaved())
            ? mWiFi.connectSaved(network.getName())
            : mWiFi.connectWithPassword(network.getName(), password),
            tr("Connecting..."));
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
