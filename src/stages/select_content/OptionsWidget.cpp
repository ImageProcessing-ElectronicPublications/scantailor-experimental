/*
    Scan Tailor - Interactive post-processing tool for scanned pages.
    Copyright (C) 2015  Joseph Artsimovich <joseph.artsimovich@gmail.com>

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

#include "OptionsWidget.h"
#include "ApplyDialog.h"
#include "Settings.h"
#include "Params.h"
#include "ScopedIncDec.h"
#include <cassert>

namespace select_content
{

OptionsWidget::OptionsWidget(
    IntrusivePtr<Settings> const& settings,
    PageSelectionAccessor const& page_selection_accessor)
    : m_ptrSettings(settings),
      m_pageSelectionAccessor(page_selection_accessor),
      m_ignoreAutoManualToggle(0)
{
    setupUi(this);

    connect(autoBtn, SIGNAL(toggled(bool)), this, SLOT(autoToggled(bool)));
    connect(manualBtn, SIGNAL(toggled(bool)), this, SLOT(manualToggled(bool)));
    connect(wholePageBtn, SIGNAL(toggled(bool)), this, SLOT(wholePageToggled(bool)));
    connect(applyToBtn, SIGNAL(applyRequested(bool)), this, SLOT(showApplyToDialog(bool)));
}

OptionsWidget::~OptionsWidget()
{
}

void
OptionsWidget::preUpdateUI(PageId const& page_id)
{
    ScopedIncDec<int> guard(m_ignoreAutoManualToggle);

    m_pageId = page_id;
    autoBtn->setChecked(true);
    autoBtn->setEnabled(false);
    manualBtn->setEnabled(false);
    wholePageBtn->setEnabled(false);
    // Until the page is ready, m_params belongs to a different page.
    applyToBtn->setEnabled(false);
}

void
OptionsWidget::postUpdateUI(Params const& params)
{
    m_params = params;
    updateModeIndication(params);
    autoBtn->setEnabled(true);
    manualBtn->setEnabled(true);
    wholePageBtn->setEnabled(true);
    applyToBtn->setEnabled(true);
}

void
OptionsWidget::manualContentBoxSet(
    ContentBox const& content_box, QSizeF const& content_size_px)
{
    if (!m_params)
    {
        return;
    }

    m_params->setContentBox(content_box);
    m_params->setContentSizePx(content_size_px);
    m_params->setMode(MODE_MANUAL);
    updateModeIndication(*m_params);
    commitCurrentParams();

    emit invalidateThumbnail(m_pageId);
}

void
OptionsWidget::autoToggled(bool const checked)
{
    if (!checked || m_ignoreAutoManualToggle)
    {
        return;
    }

    m_ptrSettings->clearPageParams(m_pageId);
    reloadPage();
}

void
OptionsWidget::manualToggled(bool const checked)
{
    if (!checked || m_ignoreAutoManualToggle || !m_params)
    {
        return;
    }

    m_params->setMode(MODE_MANUAL);
    commitCurrentParams();
}

void
OptionsWidget::wholePageToggled(bool const checked)
{
    if (!checked || m_ignoreAutoManualToggle || !m_params)
    {
        return;
    }

    m_params->requestWholePage();
    commitCurrentParams();
    reloadPage();
}

void
OptionsWidget::updateModeIndication(Params const& params)
{
    ScopedIncDec<int> guard(m_ignoreAutoManualToggle);

    if (params.isWholePage())
    {
        wholePageBtn->setChecked(true);
    }
    else if (params.mode() == MODE_AUTO)
    {
        autoBtn->setChecked(true);
    }
    else
    {
        manualBtn->setChecked(true);
    }
}

void
OptionsWidget::commitCurrentParams()
{
    assert(m_params);
    m_ptrSettings->setPageParams(m_pageId, *m_params);
}

void
OptionsWidget::reloadPage()
{
    // The reload starts later from the event loop, and a click before it has no parameters to change.
    m_params.reset();
    autoBtn->setEnabled(false);
    manualBtn->setEnabled(false);
    wholePageBtn->setEnabled(false);
    applyToBtn->setEnabled(false);
    emit reloadRequested();
}

void
OptionsWidget::showApplyToDialog(bool const to_selected_pages)
{
    ApplyDialog* dialog = new ApplyDialog(
        this, m_pageId, m_pageSelectionAccessor
    );
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    connect(
        dialog, SIGNAL(applySelection(std::set<PageId> const&)),
        this, SLOT(applySelection(std::set<PageId> const&))
    );
    if (!to_selected_pages || !dialog->applyToSelectedPages())
    {
        dialog->show();
    }
}

void
OptionsWidget::applySelection(std::set<PageId> const& pages)
{
    // A dialog can stay open while the page loads again, and then there are no parameters.
    if (pages.empty() || !m_params)
    {
        return;
    }

    Params params(*m_params);
    if (params.isWholePage())
    {
        // Each page gets a box of its own size.
        params.requestWholePage();
    }

    for (PageId const& page_id : pages)
    {
        m_ptrSettings->setPageParams(page_id, params);
        emit invalidateThumbnail(page_id);
    }
}

} // namespace select_content
