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

#include "WifiStartup.h"

#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QtConcurrent/QtConcurrent>

WifiStartup::WifiStartup(const RadioOn &radioOn, const QString &markerPath, QObject *parent)
    : QObject(parent), mRadioOn(radioOn), mMarkerPath(markerPath)
{
    connect(&mWatcher, &QFutureWatcher<bool>::finished,
            this, &WifiStartup::activationFinished);
}

void WifiStartup::applicationReady()
{
    if (mReady)
        return;
    mReady = true;

    if (released()) {
        qInfo("WifiStartup: application ready; radio state of this boot kept");
        return;
    }
    qInfo("WifiStartup: application ready; turning WiFi on");
    activate();
}

bool WifiStartup::pending() const
{
    return mReady && !released();
}

void WifiStartup::retry()
{
    if (pending())
        activate();
}

void WifiStartup::settle()
{
    mFuture.waitForFinished();
}

void WifiStartup::release()
{
    mReleased = true;

    QDir().mkpath(QFileInfo(mMarkerPath).path());
    QFile marker(mMarkerPath);
    if (!marker.open(QIODevice::WriteOnly))
        qWarning() << "WifiStartup: cannot write" << mMarkerPath;
}

bool WifiStartup::released() const
{
    return mReleased || QFile::exists(mMarkerPath);
}

void WifiStartup::activate()
{
    if (mFuture.isRunning())
        return;

    mFuture = QtConcurrent::run(mRadioOn);
    mWatcher.setFuture(mFuture);
}

void WifiStartup::activationFinished()
{
    if (mFuture.result()) {
        release();
        qInfo("WifiStartup: WiFi radio on");
    } else {
        qWarning("WifiStartup: WiFi radio could not be turned on");
    }
}
