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

#include "ApplyToButton.h"
#include <QAction>
#include <QMenu>

ApplyToButton::ApplyToButton(QWidget* parent)
    :   QToolButton(parent),
        m_pMenu(new QMenu(this)),
        m_pDialogAction(m_pMenu->addAction(QString())),
        m_toSelectedPages(false)
{
    setToolButtonStyle(Qt::ToolButtonTextOnly);
    connect(this, SIGNAL(clicked()), this, SLOT(buttonClicked()));
    connect(m_pDialogAction, SIGNAL(triggered()), this, SLOT(menuActionTriggered()));
}

void
ApplyToButton::setSelectedPageCount(int const count)
{
    bool const to_selected_pages = count > 1;
    if (to_selected_pages && !m_toSelectedPages)
    {
        // The form sets the translated text of the dialog button, so keep it for the menu.
        m_dialogText = text();
        m_pDialogAction->setText(m_dialogText);
        setMenu(m_pMenu);
        setPopupMode(QToolButton::MenuButtonPopup);
    }
    else if (!to_selected_pages && m_toSelectedPages)
    {
        setText(m_dialogText);
        setToolTip(QString());
        setMenu(0);
        setPopupMode(QToolButton::DelayedPopup);
    }
    m_toSelectedPages = to_selected_pages;

    if (to_selected_pages)
    {
        // Selected pages can be out of view, so the button shows how many pages will change.
        setText(tr("Apply to selected (%1)").arg(count));
        setToolTip(tr("Apply the setting of the current page to all selected pages."));
    }
}

void
ApplyToButton::buttonClicked()
{
    emit applyRequested(m_toSelectedPages);
}

void
ApplyToButton::menuActionTriggered()
{
    emit applyRequested(false);
}
