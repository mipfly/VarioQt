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

#ifndef ABOUTDIALOG_H
#define ABOUTDIALOG_H

#include <QDialog>
#include <QString>

class QLabel;
class QTextEdit;
class QTimer;

/* The About page: every item the old About description showed (application
   version, operating-system version, firmware version, account id, build time,
   vario serial number) plus the build identification (commit, source state,
   UTC build date and time, platform).

   Portrait: one column, "VarioQt" then "System". Landscape: the two sections
   side by side. The values are live (the vario serial number arrives after
   start-up), so they are refreshed while the page is open.
   Up/down scroll one line, button 1 closes, button 4 opens the release notes
   (what the About entry used to open directly). */
class AboutDialog : public QDialog
{
    Q_OBJECT
public:
    static void showAbout();

    /* The text of the two sections; shared with the tests. */
    static QString applicationText();
    static QString systemText();

protected:
    void showEvent(QShowEvent *event) Q_DECL_OVERRIDE;
    void hideEvent(QHideEvent *event) Q_DECL_OVERRIDE;

private slots:
    void gpioPressed(int btn);
    void refresh();

private:
    explicit AboutDialog(QWidget *parent = nullptr);
    void scrollLines(int lines);

    bool       mLandscape = false;
    QLabel    *mTitle  = nullptr;
    QTextEdit *mLeft   = nullptr;
    QTextEdit *mRight  = nullptr;   // landscape only
    QLabel    *mHint   = nullptr;
    QTimer    *mTimer  = nullptr;
};

#endif // ABOUTDIALOG_H
