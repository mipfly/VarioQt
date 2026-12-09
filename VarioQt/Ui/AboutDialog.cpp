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

#include "AboutDialog.h"

#include <QFile>
#include <QFont>
#include <QHBoxLayout>
#include <QLabel>
#include <QScrollBar>
#include <QTextEdit>
#include <QTimer>
#include <QVBoxLayout>

#include "GlobalDefines.h"
#include "Application/ApplicationManager.h"
#include "Application/BuildInfo.h"
#include "Application/Version.h"
#include "Connectivity/AccountConnectionManager.h"
#include "Hardware/HardwareManager.h"
#include "Nmea/NmeaParserManager.h"
#include "Ui/ChangeLog.h"

namespace {
const int Margin = 10;   // screen edge to dialog, like ChangeLog/Warning/MenuDialog

QTextEdit *makeColumn(QWidget *parent, const QFont &font)
{
    QTextEdit *edit = new QTextEdit(parent);
    edit->setFont(font);
    edit->setReadOnly(true);
    edit->setFrameShape(QFrame::NoFrame);
    edit->setLineWrapMode(QTextEdit::WidgetWidth);
    edit->setWordWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);   // a long id must not clip
    edit->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    edit->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    edit->verticalScrollBar()->setSingleStep(edit->fontMetrics().lineSpacing());
    return edit;
}

void setKeepingScroll(QTextEdit *edit, const QString &text)
{
    if (edit->toPlainText() == text)
        return;
    const int pos = edit->verticalScrollBar()->value();
    edit->setPlainText(text);
    edit->verticalScrollBar()->setValue(pos);
}
} // namespace

QString AboutDialog::applicationText()
{
    QStringList lines;
    lines << tr("VarioQt")
          << tr("Version: %1").arg(Version::VarioQTVersion())
          << tr("Commit: %1").arg(BuildInfo::commitShort())
          << tr("Source: %1").arg(BuildInfo::stateLabel())
          << tr("Built: %1").arg(BuildInfo::date())
          << tr("Time: %1").arg(BuildInfo::time() == QLatin1String("unknown")
                                    ? BuildInfo::time() : BuildInfo::time() + QStringLiteral(" UTC"))
          << tr("Platform: %1").arg(BuildInfo::platform());
    return lines.join("\n");
}

QString AboutDialog::systemText()
{
    QStringList lines;
    lines << tr("System")
          << tr("OS: %1").arg(Version::OSVersion().trimmed())
          << tr("Firmware: %1").arg(Version::getFirmwareVersion())
          << tr("Vario: %1").arg(NmeaParserManager::instance().varioSerialNumber())
          << QStringLiteral("id = ") + AccountConnectionManager().accountId();
    return lines.join("\n");
}

void AboutDialog::showAbout()
{
    (new AboutDialog())->QDialog::show();
}

AboutDialog::AboutDialog(QWidget *parent)
    : QDialog(parent), mLandscape(ApplicationManager::instance().landscapeMode())
{
    setWindowFlags(Qt::Dialog | Qt::FramelessWindowHint);
    setAttribute(Qt::WA_DeleteOnClose);

    QFont font(ApplicationManager::menuFontName());
    font.setPixelSize(ApplicationManager::menuFontSize());
    font.setStyleStrategy(QFont::NoAntialias);

    mTitle = new QLabel(tr("About"), this);
    mTitle->setFont(font);
    mTitle->setAlignment(Qt::AlignCenter);
    mTitle->setStyleSheet("background: black; color: white; padding: 2px;");

    mLeft = makeColumn(this, font);
    if (mLandscape)
        mRight = makeColumn(this, font);

    mHint = new QLabel(QFile::exists(ChangeLog::filePath()) ? tr("B1 close   B4 notes") : tr("B1 close"), this);
    mHint->setFont(font);
    mHint->setAlignment(Qt::AlignCenter);
    mHint->setStyleSheet("background: black; color: white; padding: 2px;");

    QVBoxLayout *layout = new QVBoxLayout(this);
    layout->setContentsMargins(1, 1, 1, 1);
    layout->setSpacing(0);
    layout->addWidget(mTitle);
    if (mLandscape) {
        QHBoxLayout *columns = new QHBoxLayout;
        columns->setSpacing(4);
        columns->setContentsMargins(4, 0, 4, 0);
        columns->addWidget(mLeft, 1);
        columns->addWidget(mRight, 1);
        layout->addLayout(columns, 1);
    } else {
        layout->addWidget(mLeft, 1);
    }
    layout->addWidget(mHint);
    setStyleSheet("AboutDialog { background: white; border: 1px solid black; }");

    refresh();

    // The vario serial number and account id can arrive after start-up.
    mTimer = new QTimer(this);
    mTimer->setInterval(1000);
    connect(mTimer, &QTimer::timeout, this, &AboutDialog::refresh);
    mTimer->start();

    connect(&HardwareManager::instance(), &HardwareManager::gpioPressed,
            this, &AboutDialog::gpioPressed);
}

void AboutDialog::refresh()
{
    if (mLandscape) {
        setKeepingScroll(mLeft, applicationText());
        setKeepingScroll(mRight, systemText());
    } else {
        setKeepingScroll(mLeft, applicationText() + "\n\n" + systemText());
    }
}

void AboutDialog::scrollLines(int lines)
{
    for (QTextEdit *edit : {mLeft, mRight}) {
        if (!edit) continue;
        QScrollBar *bar = edit->verticalScrollBar();
        bar->setValue(bar->value() + lines * bar->singleStep());
    }
}

void AboutDialog::gpioPressed(int btn)
{
    if (!ApplicationManager::instance().isActiveWidget(this))
        return;

    if (btn == ApplicationManager::instance().getDownButton())
        scrollLines(1);
    else if (btn == ApplicationManager::instance().getUpButton())
        scrollLines(-1);
    else if (btn == 4)
        ChangeLog::showNotes();     // the release notes, as About used to open directly
    else if (btn == 1)
        close();
}

void AboutDialog::showEvent(QShowEvent *event)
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

void AboutDialog::hideEvent(QHideEvent *event)
{
    QDialog::hideEvent(event);
    ApplicationManager::instance().deleteWidget(this);
}
