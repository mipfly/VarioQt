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

#ifndef CHANGELOG_H
#define CHANGELOG_H

#include <QDialog>
#include <QList>
#include <QString>
#include <QStringList>

class QLabel;
class QTextEdit;

/* "What's new": the release notes shipped with every update.

   Reads changelog.txt from the instrument's data directory — it travels in
   update.zip next to the binary, so the notes are always the ones for the
   software that is running. Newest release first; a line holding only a
   version number ("V2.2.3") or a date ("2026-09-18") opens that release.

   Shown once, on the first start after an update, and on demand from the
   About page (button 4). Up/down scroll the text a line at a time, button 1 closes,
   button 4 steps back one release, down to the oldest in the file. */
class ChangeLog : public QDialog
{
    Q_OBJECT
public:
    /* On demand (About). */
    static void showNotes();

    /* First start after an update: show the notes once, then remember the
       version so they do not come back on every boot. */
    static void showIfUpdated();

    static QString filePath();

protected:
    void showEvent(QShowEvent *event) Q_DECL_OVERRIDE;
    void hideEvent(QHideEvent *event) Q_DECL_OVERRIDE;

private slots:
    void gpioPressed(int btn);

private:
    struct Release
    {
        QString     version;
        QStringList notes;
    };

    explicit ChangeLog(QWidget *parent = nullptr);

    static QList<Release> load();
    static QString        settingsKey();
    static QString        runningBuild();

    void showRelease(int index);
    void scrollLines(int lines);

    QList<Release> mReleases;
    int            mCurrent = 0;

    QLabel    *mTitle = nullptr;
    QTextEdit *mText  = nullptr;
    QLabel    *mHint  = nullptr;
};

#endif // CHANGELOG_H
