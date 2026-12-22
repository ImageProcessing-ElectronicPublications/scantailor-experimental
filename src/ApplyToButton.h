/*
    Scan Tailor - Interactive post-processing tool for scanned pages.
    Copyright (C)  Joseph Artsimovich <joseph.artsimovich@gmail.com>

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

#ifndef APPLY_TO_BUTTON_H_
#define APPLY_TO_BUTTON_H_

#include <QString>
#include <QToolButton>

class QAction;
class QMenu;

// With more than one selected page, a click applies to these pages, and the menu opens the dialog with the other choices.
class ApplyToButton : public QToolButton
{
    Q_OBJECT
public:
    explicit ApplyToButton(QWidget* parent = 0);

    void setSelectedPageCount(int count);
signals:
    void applyRequested(bool to_selected_pages);
private slots:
    void buttonClicked();

    void menuActionTriggered();
private:
    QMenu* m_pMenu;
    QAction* m_pDialogAction;
    QString m_dialogText;
    bool m_toSelectedPages;
};

#endif
