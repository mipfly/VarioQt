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

#include "ChangeLog.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDebug>
#include <QFile>
#include <QFont>
#include <QLabel>
#include <QRegularExpression>
#include <QScrollBar>
#include <QTextEdit>
#include <QTextStream>
#include <QVBoxLayout>

#include "GlobalDefines.h"
#include "Application/ApplicationManager.h"
#include "Application/VarioQSettings.h"
#include "Hardware/HardwareManager.h"

namespace {
const char *FileName = "changelog.txt";
const int   Margin   = 10;   // screen edge to dialog, like Warning/MenuDialog
} // namespace

QString ChangeLog::filePath()
{
#ifdef __ARMEL__
    return QString("/mnt/mipfly/") + FileName;
#else
    return QString(FileName);
#endif
}

QString ChangeLog::settingsKey()
{
    return "ChangeLog/shownForBuild";
}

/* What identifies "an update": the binary that is running. The version
   string in Version.cpp is not bumped per release, so it cannot be used;
   the file's checksum changes with every build, however it got here. */
QString ChangeLog::runningBuild()
{
    QFile exe(QCoreApplication::applicationFilePath());
    if (!exe.open(QIODevice::ReadOnly))
        return QString();
    QCryptographicHash hash(QCryptographicHash::Md5);
    hash.addData(&exe);
    return QString::fromLatin1(hash.result().toHex().left(8));
}

QList<ChangeLog::Release> ChangeLog::load()
{
    QList<Release> releases;

    QFile file(filePath());
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        qDebug() << "ChangeLog: no" << filePath();
        return releases;
    }

    // A line that is only a version number or a date opens a release; '#'
    // lines are comments; everything else is a note of the release above it.
    const QRegularExpression header("^(V?\\d+(\\.\\d+)+|\\d{4}-\\d{2}-\\d{2})$");
    QTextStream in(&file);
    in.setCodec("UTF-8");
    while (!in.atEnd()) {
        const QString line = in.readLine().trimmed();
        if (line.startsWith('#'))
            continue;
        if (header.match(line).hasMatch()) {
            Release r;
            r.version = line;
            releases.append(r);
            continue;
        }
        if (line.isEmpty() || releases.isEmpty())
            continue;
        releases.last().notes.append(line);
    }
    return releases;
}

void ChangeLog::showNotes()
{
    ChangeLog *dialog = new ChangeLog();
    if (dialog->mReleases.isEmpty()) {
        delete dialog;
        return;
    }
    dialog->QDialog::show();
}

void ChangeLog::showIfUpdated()
{
    const QString running = runningBuild();
    if (running.isEmpty())
        return;

    VarioQSettings settings;
    if (settings.value(settingsKey(), "").toString() == running)
        return;

    // Remember before showing: if the pilot never closes it (or the
    // instrument is switched off with it open) it must not come back on
    // every boot.
    settings.setValue(settingsKey(), running);
    showNotes();
}

ChangeLog::ChangeLog(QWidget *parent)
    : QDialog(parent), mReleases(load())
{
    setWindowFlags(Qt::Dialog | Qt::FramelessWindowHint);
    setAttribute(Qt::WA_DeleteOnClose);

    QFont font(ApplicationManager::menuFontName());
    font.setPixelSize(ApplicationManager::menuFontSize());
    font.setStyleStrategy(QFont::NoAntialias);

    mTitle = new QLabel(this);
    mTitle->setFont(font);
    mTitle->setAlignment(Qt::AlignCenter);
    mTitle->setStyleSheet("background: black; color: white; padding: 2px;");

    mText = new QTextEdit(this);
    mText->setFont(font);
    mText->setReadOnly(true);
    mText->setFrameShape(QFrame::NoFrame);
    mText->setLineWrapMode(QTextEdit::WidgetWidth);
    mText->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    mText->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    // The arrows move the text one line, not one page.
    mText->verticalScrollBar()->setSingleStep(mText->fontMetrics().lineSpacing());

    mHint = new QLabel(this);
    mHint->setFont(font);
    mHint->setAlignment(Qt::AlignCenter);
    mHint->setStyleSheet("background: black; color: white; padding: 2px;");

    QVBoxLayout *layout = new QVBoxLayout(this);
    layout->setContentsMargins(1, 1, 1, 1);
    layout->setSpacing(0);
    layout->addWidget(mTitle);
    layout->addWidget(mText, 1);
    layout->addWidget(mHint);
    setStyleSheet("ChangeLog { background: white; border: 1px solid black; }");

    showRelease(0);   // newest first: what the update just installed

    connect(&HardwareManager::instance(), &HardwareManager::gpioPressed,
            this, &ChangeLog::gpioPressed);
}

void ChangeLog::showRelease(int index)
{
    if (index < 0 || index >= mReleases.count())
        return;
    mCurrent = index;

    const Release &r = mReleases.at(index);
    mTitle->setText(index == 0 ? tr("What's new (%1)").arg(r.version) : r.version);
    mText->setPlainText(r.notes.join("\n"));
    mText->verticalScrollBar()->setValue(0);

    const bool older = index + 1 < mReleases.count();
    mHint->setText(older ? tr("B1 close   B4 older (%1/%2)").arg(index + 1).arg(mReleases.count())
                         : tr("B1 close   (%1/%2)").arg(index + 1).arg(mReleases.count()));
}

void ChangeLog::scrollLines(int lines)
{
    QScrollBar *bar = mText->verticalScrollBar();
    bar->setValue(bar->value() + lines * bar->singleStep());
}

void ChangeLog::gpioPressed(int btn)
{
    if (!ApplicationManager::instance().isActiveWidget(this))
        return;

    if (btn == ApplicationManager::instance().getDownButton())
        scrollLines(1);
    else if (btn == ApplicationManager::instance().getUpButton())
        scrollLines(-1);
    else if (btn == 4)
        showRelease(mCurrent + 1);    // stays put on the oldest release
    else if (btn == 1)
        close();
}

void ChangeLog::showEvent(QShowEvent *event)
{
    QDialog::showEvent(event);

    // Nearly full screen, either way round.
    const bool landscape = ApplicationManager::instance().landscapeMode();
    const int  screenW   = landscape ? LCD_HEIGHT : LCD_WIDTH;
    const int  screenH   = landscape ? LCD_WIDTH  : LCD_HEIGHT;
    setFixedSize(screenW - 2 * Margin, screenH - 2 * Margin);
    move(Margin, Margin);

    ApplicationManager::instance().pushNewWidget(this);
}

void ChangeLog::hideEvent(QHideEvent *event)
{
    QDialog::hideEvent(event);
    ApplicationManager::instance().deleteWidget(this);
}
